/*================================================================================
RayGene3D Framework
--------------------------------------------------------------------------------
RayGene3D is licensed under MIT License
================================================================================
The MIT License
--------------------------------------------------------------------------------
Copyright (c) 2021

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
================================================================================*/


#include "property.h"

#include <cmath>
#include <filesystem>
#include <random>

#include <fstream>
#include <iomanip>
#include <regex>
#include <stdexcept>


namespace RayGene3D
{
  namespace
  {
    // Binary payloads are stored in files named after their MD5 digest.
    // The name is 16 bytes, each written as "-xx" (hex), which gives 48 characters.
    constexpr size_t HASH_NAME_LENGTH = 48;
    constexpr size_t HASH_NAME_BYTES = 16;
    constexpr const char* CACHE_DIRECTORY = "cache/";

    constexpr size_t MAX_DEPTH = 128;

    // Count each reference because loading creates an independent Raw per occurrence.
    constexpr uint64_t MAX_BINARY_BYTES = 4ULL << 30; // 4 GiB

    void CheckDepth(size_t depth)
    {
      if (depth > MAX_DEPTH)
        throw std::length_error("property nesting exceeds 128 levels");
    }

    // Inspect the slot directly so a temporary shared_ptr does not inflate use_count.
    Property& EnsureArrayItem(Property& property, size_t index, Property::Type type)
    {
      auto* array = property.TryGet<Property::array_t>();
      if (!array) throw std::bad_variant_access();
      auto& item = array->at(index);
      if (!item || item.use_count() > 1)
        item = std::make_shared<Property>(type);
      return *item;
    }

    // Reads a typed scalar from an array slot. A short array, a null slot, or the wrong
    // element type is reported with an exception instead of a null dereference.
    template<typename T>
    T ReadArrayValue(const Property& property, size_t index)
    {
      const auto* array = property.TryGet<Property::array_t>();
      if (array == nullptr || index >= array->size())
      {
        throw std::out_of_range("property array is missing the requested element");
      }

      const auto& item = (*array)[index];
      if (!item)
      {
        throw std::logic_error("property array element is null");
      }

      const auto* value = item->TryGet<T>();
      if (value == nullptr)
      {
        throw std::logic_error("property array element has the wrong type");
      }

      return *value;
    }

    // Returns true if the string has the shape of a binary payload name.
    bool IsHashName(const std::string& value)
    {
      static const std::regex hash_pattern("^(-[a-f0-9][a-f0-9]){16}$");
      return value.length() == HASH_NAME_LENGTH && std::regex_match(value, hash_pattern);
    }

    // Builds the payload name for the given bytes: MD5 digest, hex encoded, with a '-' before each byte.
    std::string EncodeHashName(const uint8_t* bytes, size_t size)
    {
      digestpp::md5 hash_provider;
      if (size) hash_provider.absorb(bytes, size);
      const auto hash = hash_provider.hexdigest();

      std::string name;
      name.reserve(HASH_NAME_LENGTH);
      for (size_t i = 0; i < HASH_NAME_BYTES; ++i)
      {
        name += '-';
        name += hash[2 * i + 0];
        name += hash[2 * i + 1];
      }
      return name;
    }

    constexpr unsigned PROPERTY_VERSION = 2;
    using BinaryMap = std::map<SPtrProperty, std::string>;

    SPtrProperty ParseNode(const nlohmann::json& node, BinaryMap* binaries, size_t depth = 0)
    {
      CheckDepth(depth);
      switch (node.type())
      {
      case nlohmann::json::value_t::null:
      {
        return std::make_shared<Property>(Property::TYPE_UNDEFINED);
      }
      case nlohmann::json::value_t::object:
      {
        auto property = std::make_shared<Property>(Property::TYPE_OBJECT);
        for (auto it = node.begin(); it != node.end(); ++it)
        {
          property->SetObjectItem(it.key(), ParseNode(it.value(), binaries, depth + 1));
        }
        return property;
      }
      case nlohmann::json::value_t::array:
      {
        auto property = std::make_shared<Property>(Property::TYPE_ARRAY);
        property->ResizeArray(node.size());
        for (size_t i = 0; i < node.size(); ++i)
        {
          property->SetArrayItem(i, ParseNode(node[i], binaries, depth + 1));
        }
        return property;
      }
      case nlohmann::json::value_t::string:
      {
        const auto value = node.get<std::string>();
        if (binaries && IsHashName(value))
        {
          auto property = std::make_shared<Property>(Property::TYPE_RAW);
          binaries->emplace(property, value);
          return property;
        }
        return std::make_shared<Property>(value);
      }
      case nlohmann::json::value_t::boolean:
      {
        return std::make_shared<Property>(node.get<Property::bool_t>());
      }
      case nlohmann::json::value_t::number_integer:
      {
        const auto value = node.get<nlohmann::json::number_integer_t>();
        if (value < std::numeric_limits<Property::sint_t>::min() || value > std::numeric_limits<Property::sint_t>::max())
          throw std::out_of_range("property integer outside sint_t range");
        return std::make_shared<Property>(static_cast<Property::sint_t>(value));
      }
      case nlohmann::json::value_t::number_unsigned:
      {
        const auto value = node.get<nlohmann::json::number_unsigned_t>();
        if (value > std::numeric_limits<Property::uint_t>::max())
          throw std::out_of_range("property unsigned outside uint_t range");
        return std::make_shared<Property>(static_cast<Property::uint_t>(value));
      }
      case nlohmann::json::value_t::number_float:
      {
        const auto value = node.get<nlohmann::json::number_float_t>();
        if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<Property::real_t>::max())
          throw std::out_of_range("property float outside real_t range");
        const auto narrowed = static_cast<Property::real_t>(value);
        if (value != 0 && narrowed == 0)
          throw std::out_of_range("property float underflows real_t");
        return std::make_shared<Property>(narrowed);
      }
      default:
      {
        return std::make_shared<Property>(Property::TYPE_UNDEFINED);
      }
      }
    }
  }

  namespace
  {
    // Grows an array so that it holds at least count slots. New slots are null.
    void EnsureArraySize(Property& property, size_t count)
    {
      if (property.GetArraySize() < count)
      {
        property.ResizeArray(count);
      }
    }
  }

  void Property::FromFMat3x4(const glm::f32mat3x4& mat)
  {
    EnsureArraySize(*this, 12);
    for (uint32_t i = 0; i < 3; ++i)
    {
      for (uint32_t j = 0; j < 4; ++j)
      {
        EnsureArrayItem(*this, i * 4 + j, TYPE_REAL).SetReal(mat[i][j]);
      }
    }
  }

  void Property::FromFVec4(const glm::f32vec4& vec)
  {
    EnsureArraySize(*this, 4);
    for (uint32_t i = 0; i < 4; ++i)
    {
      EnsureArrayItem(*this, i, TYPE_REAL).SetReal(vec[i]);
    }
  }

  void Property::FromFVec3(const glm::f32vec3& vec)
  {
    EnsureArraySize(*this, 3);
    for (uint32_t i = 0; i < 3; ++i)
    {
      EnsureArrayItem(*this, i, TYPE_REAL).SetReal(vec[i]);
    }
  }

  void Property::FromFVec2(const glm::f32vec2& vec)
  {
    EnsureArraySize(*this, 2);
    for (uint32_t i = 0; i < 2; ++i)
    {
      EnsureArrayItem(*this, i, TYPE_REAL).SetReal(vec[i]);
    }
  }

  void Property::FromFloat(float value)
  {
    SetReal(value);
  }

  void Property::FromUVec4(const glm::u32vec4& vec)
  {
    EnsureArraySize(*this, 4);
    for (uint32_t i = 0; i < 4; ++i)
    {
      EnsureArrayItem(*this, i, TYPE_UINT).SetUint(vec[i]);
    }
  }

  void Property::FromUVec3(const glm::u32vec3& vec)
  {
    EnsureArraySize(*this, 3);
    for (uint32_t i = 0; i < 3; ++i)
    {
      EnsureArrayItem(*this, i, TYPE_UINT).SetUint(vec[i]);
    }
  }

  void Property::FromUVec2(const glm::u32vec2& vec)
  {
    EnsureArraySize(*this, 2);
    for (uint32_t i = 0; i < 2; ++i)
    {
      EnsureArrayItem(*this, i, TYPE_UINT).SetUint(vec[i]);
    }
  }

  void Property::FromUInt(uint32_t value)
  {
    SetUint(value);
  }

  glm::f32mat3x4 Property::ToFMat3x4() const
  {
    glm::f32mat3x4 mat{};
    for (uint32_t i = 0; i < 3; ++i)
    {
      for (uint32_t j = 0; j < 4; ++j)
      {
        mat[i][j] = ReadArrayValue<real_t>(*this, i * 4 + j);
      }
    }
    return mat;
  }

  glm::f32vec4 Property::ToFVec4() const
  {
    glm::f32vec4 vec{};
    for (uint32_t i = 0; i < 4; ++i)
    {
      vec[i] = ReadArrayValue<real_t>(*this, i);
    }
    return vec;
  }

  glm::f32vec3 Property::ToFVec3() const
  {
    glm::f32vec3 vec{};
    for (uint32_t i = 0; i < 3; ++i)
    {
      vec[i] = ReadArrayValue<real_t>(*this, i);
    }
    return vec;
  }

  glm::f32vec2 Property::ToFVec2() const
  {
    glm::f32vec2 vec{};
    for (uint32_t i = 0; i < 2; ++i)
    {
      vec[i] = ReadArrayValue<real_t>(*this, i);
    }
    return vec;
  }

  float Property::ToFloat() const
  {
    return GetReal();
  }

  glm::u32vec4 Property::ToUVec4() const
  {
    glm::u32vec4 vec{};
    for (uint32_t i = 0; i < 4; ++i)
    {
      vec[i] = ReadArrayValue<uint_t>(*this, i);
    }
    return vec;
  }

  glm::u32vec3 Property::ToUVec3() const
  {
    glm::u32vec3 vec{};
    for (uint32_t i = 0; i < 3; ++i)
    {
      vec[i] = ReadArrayValue<uint_t>(*this, i);
    }
    return vec;
  }

  glm::u32vec2 Property::ToUVec2() const
  {
    glm::u32vec2 vec{};
    for (uint32_t i = 0; i < 2; ++i)
    {
      vec[i] = ReadArrayValue<uint_t>(*this, i);
    }
    return vec;
  }

  uint32_t Property::ToUInt() const
  {
    return GetUint();
  }

  std::shared_ptr<Property> Property::MakeObject(std::initializer_list<std::pair<const std::string, std::shared_ptr<Property>>> items)
  {
    auto property = std::make_shared<Property>(TYPE_OBJECT);
    for (const auto& [name, item] : items)
    {
      property->SetObjectItem(name, item);
    }
    return property;
  }

  std::shared_ptr<Property> Property::MakeArray(std::initializer_list<std::shared_ptr<Property>> items)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->ResizeArray(items.size());
    size_t index = 0;
    for (const auto& item : items)
    {
      property->SetArrayItem(index++, item);
    }
    return property;
  }

  std::shared_ptr<Property> Property::MakeFVec2(const glm::f32vec2& vec)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromFVec2(vec);
    return property;
  }

  std::shared_ptr<Property> Property::MakeFVec3(const glm::f32vec3& vec)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromFVec3(vec);
    return property;
  }

  std::shared_ptr<Property> Property::MakeFVec4(const glm::f32vec4& vec)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromFVec4(vec);
    return property;
  }

  std::shared_ptr<Property> Property::MakeFMat3x4(const glm::f32mat3x4& mat)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromFMat3x4(mat);
    return property;
  }

  std::shared_ptr<Property> Property::MakeUVec2(const glm::u32vec2& vec)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromUVec2(vec);
    return property;
  }

  std::shared_ptr<Property> Property::MakeUVec3(const glm::u32vec3& vec)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromUVec3(vec);
    return property;
  }

  std::shared_ptr<Property> Property::MakeUVec4(const glm::u32vec4& vec)
  {
    auto property = std::make_shared<Property>(TYPE_ARRAY);
    property->FromUVec4(vec);
    return property;
  }

  static nlohmann::json SerializeNode(const SPtrProperty& property,
    std::map<SPtrProperty, std::string>& binaries, std::vector<const Property*>& ancestors, uint64_t& remaining)
  {
    CheckDepth(ancestors.size());
    nlohmann::json json;
    if (!property)
    {
      return json;
    }

    if (std::find(ancestors.begin(), ancestors.end(), property.get()) != ancestors.end())
      throw std::logic_error("cycle in property tree");
    ancestors.push_back(property.get());

    switch (property->GetType())
    {
    case Property::TYPE_BOOL:
    {
      json = property->GetBool();
      break;
    }
    case Property::TYPE_REAL:
    {
      if (!std::isfinite(property->GetReal()))
        throw std::out_of_range("cannot serialize a non-finite property");
      json = property->GetReal();
      break;
    }
    case Property::TYPE_SINT:
    {
      json = property->GetSint();
      break;
    }
    case Property::TYPE_UINT:
    {
      json = property->GetUint();
      break;
    }
    case Property::TYPE_STRING:
    {
      json = property->GetString();
      break;
    }
    case Property::TYPE_OBJECT:
    {
      // An empty object must stay an object, so start from an explicit empty object.
      json = nlohmann::json::object();
      for (const auto& [key, value] : *property->TryGet<Property::object_t>())
      {
        if (value)
          json[key] = SerializeNode(value, binaries, ancestors, remaining);
      }
      break;
    }
    case Property::TYPE_ARRAY:
    {
      // An empty array must stay an array, so start from an explicit empty array.
      // Null slots are written as JSON null so that element indices survive a round trip.
      json = nlohmann::json::array();
      for (const auto& value : *property->TryGet<Property::array_t>())
      {
        json.push_back(SerializeNode(value, binaries, ancestors, remaining));
      }
      break;
    }
    case Property::TYPE_RAW:
    {
      const auto [bytes, size] = property->GetRawBytes(0);
      PropertyIO::CheckSize(size, remaining, "raw payload");
      const auto name = EncodeHashName(bytes, size);

      json = name;
      binaries[property] = name;
      break;
    }
    case Property::TYPE_UNDEFINED:
    {
      json = nullptr;
      break;
    }
    }

    ancestors.pop_back();
    return json;
  }

  nlohmann::json Property::ToJSON(const std::shared_ptr<Property>& property, std::map<std::shared_ptr<Property>, std::string>& binaries)
  {
    std::vector<const Property*> ancestors;
    uint64_t remaining = MAX_BINARY_BYTES;
    BinaryMap pending;
    auto root = SerializeNode(property, pending, ancestors, remaining);
    nlohmann::json document;
    document["version"] = PROPERTY_VERSION;
    document["root"] = std::move(root);
    for (auto& [key, digest] : pending) binaries.insert_or_assign(key, std::move(digest));
    return document;
  }

  std::shared_ptr<Property> Property::FromJSON(const nlohmann::json& node, BinaryMap& binaries)
  {
    const auto* root = &node;
    if (node.contains("version") && node.contains("root"))
    {
      const auto& version = node.at("version");
      if (!version.is_number_integer() || version != PROPERTY_VERSION)
        throw std::invalid_argument("unsupported RayGene3D property version");
      if (node.size() != 2)
        throw std::invalid_argument("invalid RayGene3D property document");
      root = &node.at("root");
    }

    BinaryMap pending;
    auto property = ParseNode(*root, &pending);
    binaries.merge(pending);
    return property;
  }

  std::shared_ptr<Property> ParseJSON(const nlohmann::json& node)
  {
    // Binary hash strings are not resolved here (no binaries map), so they are parsed as plain strings.
    return ParseNode(node, nullptr);
  }

  std::shared_ptr<Property> CreateFMat3x4Property()
  {
    return Property::MakeFMat3x4(glm::f32mat3x4(0.0f));
  }

  std::shared_ptr<Property> CreateFVec4Property()
  {
    return Property::MakeFVec4(glm::f32vec4(0.0f));
  }

  std::shared_ptr<Property> CreateFVec3Property()
  {
    return Property::MakeFVec3(glm::f32vec3(0.0f));
  }

  std::shared_ptr<Property> CreateFVec2Property()
  {
    return Property::MakeFVec2(glm::f32vec2(0.0f));
  }

  std::shared_ptr<Property> CreateFloatProperty()
  {
    return Property::MakeReal(0.0f);
  }

  std::shared_ptr<Property> CreateUVec4Property()
  {
    return Property::MakeUVec4(glm::u32vec4(0u));
  }

  std::shared_ptr<Property> CreateUVec3Property()
  {
    return Property::MakeUVec3(glm::u32vec3(0u));
  }

  std::shared_ptr<Property> CreateUVec2Property()
  {
    return Property::MakeUVec2(glm::u32vec2(0u));
  }

  std::shared_ptr<Property> CreateUIntProperty()
  {
    return Property::MakeUInt(0u);
  }

  std::shared_ptr<Property> CreateTextureProperty(std::pair<Raw*, uint32_t> raws,
    Format format, uint32_t size_x, uint32_t size_y, uint32_t size_z, uint32_t mipmap, uint32_t layers)
  {
    if (raws.second > 0u && raws.first == nullptr)
    {
      throw std::invalid_argument("texture raws pointer is null");
    }

    auto root_property = Property::MakeObject({});
    root_property->SetObjectItem("format", Property::MakeUInt(static_cast<uint32_t>(format)));
    root_property->SetObjectItem("size_x", Property::MakeUInt(size_x));
    root_property->SetObjectItem("size_y", Property::MakeUInt(size_y));
    root_property->SetObjectItem("size_z", Property::MakeUInt(size_z));
    root_property->SetObjectItem("mipmap", Property::MakeUInt(mipmap));
    root_property->SetObjectItem("layers", Property::MakeUInt(layers));

    auto raws_property = std::make_shared<Property>(Property::TYPE_ARRAY);
    raws_property->ResizeArray(raws.second);
    root_property->SetObjectItem("raws", raws_property);

    for (uint32_t i = 0u; i < raws.second; ++i)
    {
      auto raw_property = Property::MakeRaw(std::move(raws.first[i]));
      raws_property->SetArrayItem(i, raw_property);
    }

    return root_property;
  }

  std::shared_ptr<Property> CreateBufferProperty(Raw&& raw, uint32_t stride, uint32_t count)
  {
    auto root_property = Property::MakeObject({});
    root_property->SetObjectItem("stride", Property::MakeUInt(stride));
    root_property->SetObjectItem("count", Property::MakeUInt(count));
    root_property->SetObjectItem("raw", Property::MakeRaw(std::move(raw)));
    return root_property;
  }

  namespace
  {
    namespace fs = std::filesystem;

    // Reserve an exclusive staging directory on the destination filesystem.
    template<typename Write>
    void WriteAtomically(const fs::path& path, Write write)
    {
      const auto parent = path.parent_path();
      if (!parent.empty()) fs::create_directories(parent);
      std::random_device random;
      const auto staging = parent / (".property-" + std::to_string(random()));
      const auto temp = staging / "data";
      if (!fs::create_directory(staging))
        throw std::runtime_error("failed to reserve staging directory: " + staging.string());

      try
      {
        std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
        if (!stream)
          throw std::runtime_error("failed to open temporary file for: " + path.string());
        write(stream);
        stream.close();
        if (!stream)
          throw std::runtime_error("failed to write or close: " + path.string());
        fs::rename(temp, path);
      }
      catch (...)
      {
        std::error_code ignored;
        fs::remove(temp, ignored);
        fs::remove(staging, ignored);
        throw;
      }
      std::error_code ignored;
      fs::remove(staging, ignored);
    }
  }

  std::streamsize PropertyIO::CheckSize(uintmax_t size, uint64_t& remaining, const std::string& name)
  {
    if (size > remaining || size > std::numeric_limits<size_t>::max()
        || size > static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max()))
      throw std::length_error("property binary exceeds size limit: " + name);
    remaining -= size;
    return static_cast<std::streamsize>(size);
  }

  void PropertyIO::Save(const std::string& directory, const std::string& cache,
    const std::string& name, const SPtrProperty& root)
  {
    std::map<SPtrProperty, std::string> binaries;
    const auto json = Property::ToJSON(root, binaries);
    for (const auto& [key, digest] : binaries)
    {
      const auto path = fs::path(cache) / (name + digest);
      const auto [bytes, size] = key->GetRawBytes();
      const auto count = static_cast<std::streamsize>(size); // Checked during serialization.
      WriteAtomically(path, [&](std::ostream& stream) {
        if (count) stream.write(reinterpret_cast<const char*>(bytes), count);
      });
    }

    // Content-addressed files can be published first. Only the manifest commits the save.
    WriteAtomically(fs::path(directory) / (name + ".json"), [&](std::ostream& stream) {
      stream << std::setw(4) << json << '\n';
    });
  }

  SPtrProperty PropertyIO::Load(const std::string& directory, const std::string& cache,
    const std::string& name)
  {
    const auto manifest = fs::path(directory) / (name + ".json");
    std::ifstream stream(manifest);
    if (!stream)
      throw std::runtime_error("failed to open property file: " + manifest.string());

    const auto json = nlohmann::json::parse(stream, [](int depth, nlohmann::json::parse_event_t event, auto&) {
      if (event != nlohmann::json::parse_event_t::key)
      {
        // Allow the document wrapper. ParseNode checks logical depth.
        if (depth > static_cast<int>(MAX_DEPTH + 1))
          throw std::length_error("property JSON nesting exceeds limit");
      }
      return true;
    });
    if (stream.bad())
      throw std::runtime_error("failed to read property file: " + manifest.string());

    std::map<SPtrProperty, std::string> binaries;
    auto root = Property::FromJSON(json, binaries);
    uint64_t remaining = MAX_BINARY_BYTES;
    for (const auto& [key, digest] : binaries)
    {
      const auto path = fs::path(cache) / (name + digest);
      std::ifstream file(path, std::ios::binary | std::ios::ate);
      if (!file)
        throw std::runtime_error("failed to open property binary: " + path.string());
      const auto end = static_cast<std::streamoff>(file.tellg());
      if (end < 0)
        throw std::runtime_error("failed to measure property binary: " + path.string());

      const auto count = PropertyIO::CheckSize(static_cast<uintmax_t>(end), remaining, path.string());
      file.seekg(0);
      Raw data(static_cast<size_t>(count));
      if (count) file.read(reinterpret_cast<char*>(data.Data()), count);
      if (!file || file.peek() != std::char_traits<char>::eof() || file.bad())
        throw std::runtime_error("failed to read property binary: " + path.string());
      if (EncodeHashName(data.Data(), data.Size()) != digest)
        throw std::runtime_error("property binary checksum mismatch: " + path.string());
      key->SetRaw(std::move(data));
    }
    return root;
  }

  void SaveProperty(const std::string& directory, const std::string& name, const SPtrProperty& root)
  {
    PropertyIO::Save(directory, CACHE_DIRECTORY, name, root);
  }

  SPtrProperty LoadProperty(const std::string& directory, const std::string& name)
  {
    return PropertyIO::Load(directory, CACHE_DIRECTORY, name);
  }
}
