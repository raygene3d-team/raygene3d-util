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


#pragma once
#include "types.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <ios>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>
#include <digestpp/digestpp.hpp>


namespace RayGene3D
{
  // Tree of values: scalars, strings, objects, arrays and raw byte blobs.
  // The variant alternatives are declared in the same order as the Type enum,
  // so GetType() can map the variant index directly to a Type.
  class Property
  {
  public:
    enum Type
    {
      TYPE_UNDEFINED = 0,
      TYPE_BOOL = 1,
      TYPE_REAL = 2,
      TYPE_SINT = 3,
      TYPE_UINT = 4,
      TYPE_STRING = 5,
      TYPE_OBJECT = 6,
      TYPE_ARRAY = 7,
      TYPE_RAW = 8,
    };

  public:
    typedef std::monostate undefined_t;
    typedef bool bool_t;
    typedef float real_t;
    typedef int32_t sint_t;
    typedef uint32_t uint_t;
    typedef std::string string_t;
    typedef std::map<std::string, std::shared_ptr<Property>> object_t;
    typedef std::vector<std::shared_ptr<Property>> array_t;
    typedef Raw raw_t;
    typedef std::variant<undefined_t, bool_t, real_t, sint_t, uint_t, string_t, object_t, array_t, raw_t> value_t;

    // GetType() relies on this ordering. These checks fail to compile if the variant and the enum drift apart.
    static_assert(std::variant_size_v<value_t> == static_cast<size_t>(TYPE_RAW) + 1,
      "value_t must have one alternative per Type");
    static_assert(std::is_same_v<std::variant_alternative_t<static_cast<size_t>(TYPE_REAL), value_t>, real_t>,
      "value_t order must match Type");
    static_assert(std::is_same_v<std::variant_alternative_t<static_cast<size_t>(TYPE_SINT), value_t>, sint_t>,
      "value_t order must match Type");
    static_assert(std::is_same_v<std::variant_alternative_t<static_cast<size_t>(TYPE_UINT), value_t>, uint_t>,
      "value_t order must match Type");

  protected:
    value_t _value;

  public:
    // Creates a property of the given type with default (empty/zero) content.
    explicit Property(Type type)
    {
      switch (type)
      {
      case TYPE_UNDEFINED:  _value.emplace<undefined_t>(); break;
      case TYPE_BOOL:       _value.emplace<bool_t>(); break;
      case TYPE_REAL:       _value.emplace<real_t>(); break;
      case TYPE_SINT:       _value.emplace<sint_t>(); break;
      case TYPE_UINT:       _value.emplace<uint_t>(); break;
      case TYPE_STRING:     _value.emplace<string_t>(); break;
      case TYPE_OBJECT:     _value.emplace<object_t>(); break;
      case TYPE_ARRAY:      _value.emplace<array_t>(); break;
      case TYPE_RAW:        _value.emplace<raw_t>(); break;
      default:
        throw std::invalid_argument("unknown property type");
      }
    }
    explicit Property(bool_t value) : _value(value) {}
    explicit Property(real_t value) : _value(value) {}
    explicit Property(sint_t value) : _value(value) {}
    explicit Property(uint_t value) : _value(value) {}
    // Prevent C strings from selecting the bool constructor.
    explicit Property(const char*) = delete;
    explicit Property(const string_t& value) : _value(value) {}
    explicit Property(string_t&& value) : _value(std::move(value)) {}
    explicit Property(object_t&& value) : _value(std::move(value)) {}
    explicit Property(array_t&& value) : _value(std::move(value)) {}
    explicit Property(raw_t&& value) : _value(std::move(value)) {}
    explicit Property(std::pair<const uint8_t*, size_t> values) : _value(raw_t(values)) {}

    Property(const Property&) = delete;
    Property& operator=(const Property&) = delete;
    ~Property() = default;

    // ---- Type introspection (non-throwing) ----
    Type GetType() const noexcept { return static_cast<Type>(_value.index()); }
    template<typename T> bool Is() const noexcept { return std::holds_alternative<T>(_value); }

    // Non-throwing typed access: returns nullptr if the property holds a different type.
    template<typename T> const T* TryGet() const noexcept { return std::get_if<T>(&_value); }
    template<typename T> T* TryGet() noexcept { return std::get_if<T>(&_value); }

    // ---- Scalars ----
    // Setters never throw. Getters throw std::bad_variant_access on a type mismatch.
    void SetBool(bool_t value) noexcept { _value = value; }
    bool_t GetBool() const { return std::get<bool_t>(_value); }
    void SetSint(sint_t value) noexcept { _value = value; }
    sint_t GetSint() const { return std::get<sint_t>(_value); }
    void SetUint(uint_t value) noexcept { _value = value; }
    uint_t GetUint() const { return std::get<uint_t>(_value); }
    void SetReal(real_t value) noexcept { _value = value; }
    real_t GetReal() const { return std::get<real_t>(_value); }

    void SetString(const string_t& value) { _value = value; }
    const string_t& GetString() const { return std::get<string_t>(_value); }

    // ---- Object ----
    // Child lookups return owning handles that survive container changes.
    // GetObjectItem throws std::out_of_range if the key is missing. Use FindObjectItem for a non-throwing lookup.
    std::shared_ptr<Property> GetObjectItem(const std::string& name) const { return std::get<object_t>(_value).at(name); }
    void SetObjectItem(const std::string& name, const std::shared_ptr<Property>& property) { std::get<object_t>(_value)[name] = property; }
    // An absent key, null child or non-object returns nullptr. HasObjectItem distinguishes null from absent.
    std::shared_ptr<Property> FindObjectItem(const std::string& name) const noexcept
    {
      const auto* object = TryGet<object_t>();
      if (object == nullptr)
      {
        return nullptr;
      }
      const auto it = object->find(name);
      return it != object->end() ? it->second : nullptr;
    }
    bool HasObjectItem(const std::string& name) const
    {
      const auto& object = std::get<object_t>(_value);
      return object.find(name) != object.end();
    }
    void RemoveObjectItem(const std::string& name) { std::get<object_t>(_value).erase(name); }
    size_t GetObjectSize() const { return std::get<object_t>(_value).size(); }

    // ---- Array ----
    // GetArrayItem and SetArrayItem throw std::out_of_range for an invalid index.
    // Slots created by ResizeArray() are null until they are assigned.
    std::shared_ptr<Property> GetArrayItem(size_t index) const { return std::get<array_t>(_value).at(index); }
    void SetArrayItem(size_t index, const std::shared_ptr<Property>& property) { std::get<array_t>(_value).at(index) = property; }
    void PushBackArrayItem(const std::shared_ptr<Property>& property) { std::get<array_t>(_value).push_back(property); }
    size_t GetArraySize() const { return std::get<array_t>(_value).size(); }
    void ResizeArray(size_t size) { std::get<array_t>(_value).resize(size); }
    // Kept for backward compatibility. Identical to ResizeArray().
    void SetArraySize(size_t size) { ResizeArray(size); }

    // ---- Raw ----
    // AllocateRaw throws std::logic_error if the payload is already allocated.
    void AllocateRaw(size_t size) { std::get<raw_t>(_value).Allocate(size); }
    void FreeRaw() { std::get<raw_t>(_value).Free(); }
    void SetRawBytes(std::pair<const uint8_t*, size_t> bytes, size_t offset = 0u) { std::get<raw_t>(_value).SetBytes(bytes, offset); }
    std::pair<const uint8_t*, size_t> GetRawBytes(size_t offset = 0u) const { return std::get<raw_t>(_value).GetBytes(offset); }
    std::pair<uint8_t*, size_t> AccessRawBytes() { return std::get<raw_t>(_value).AccessBytes(); }
    template<RawItem T> void SetRawItem(const T& item, size_t index) { GetRaw().SetItem<T>(item, index); }
    template<RawItem T> T GetRawItem(size_t index) const { return GetRaw().GetItem<T>(index); }
    template<RawItem T> void SetRawItems(std::pair<const T*, size_t> items, size_t offset = 0u) { GetRaw().SetItems<T>(items, offset); }
    // Copy directly from a span returned by GetRawItems().
    template<RawItem T, size_t Extent> void SetRawItems(std::span<const T, Extent> items, size_t offset = 0u) { GetRaw().SetItems(items, offset); }
    template<RawItem T = uint8_t> std::span<const T> GetRawItems(size_t offset = 0u) const { return GetRaw().GetItems<T>(offset); }
    template<RawItem T = uint8_t> std::span<T> AccessRawItems(size_t offset = 0u) { return GetRaw().AccessItems<T>(offset); }

    // Transfers ownership of the payload into this property. The source is left empty.
    void SetRaw(Raw&& raw) { std::get<raw_t>(_value) = std::move(raw); }
    Raw& GetRaw() { return std::get<raw_t>(_value); }
    const Raw& GetRaw() const { return std::get<raw_t>(_value); }
    // Moves the payload out, leaving this property's raw empty.
    Raw TakeRaw() { return std::move(std::get<raw_t>(_value)); }

    // ---- Vector/matrix conversions (array-of-scalars representation) ----
    // Component writes detach shared children and preserve any trailing slots.
    void FromFMat3x4(const glm::f32mat3x4& mat);
    void FromFVec4(const glm::f32vec4& vec);
    void FromFVec3(const glm::f32vec3& vec);
    void FromFVec2(const glm::f32vec2& vec);
    void FromFloat(float value);
    void FromUVec4(const glm::u32vec4& vec);
    void FromUVec3(const glm::u32vec3& vec);
    void FromUVec2(const glm::u32vec2& vec);
    void FromUInt(uint32_t value);

    // These read array elements. They throw std::out_of_range if the array is too short
    // and std::logic_error if an element is null or has the wrong type.
    glm::f32mat3x4 ToFMat3x4() const;
    glm::f32vec4 ToFVec4() const;
    glm::f32vec3 ToFVec3() const;
    glm::f32vec2 ToFVec2() const;
    float ToFloat() const;
    glm::u32vec4 ToUVec4() const;
    glm::u32vec3 ToUVec3() const;
    glm::u32vec2 ToUVec2() const;
    uint32_t ToUInt() const;

  public:
    // Named factories for container properties, replacing the former
    // allocator-based constructors which were ambiguous.
    static std::shared_ptr<Property> MakeObject(std::initializer_list<std::pair<const std::string, std::shared_ptr<Property>>> items);
    static std::shared_ptr<Property> MakeArray(std::initializer_list<std::shared_ptr<Property>> items);

    // Scalar factories: replace std::make_shared<Property>(Property::uint_t(x)) boilerplate.
    static std::shared_ptr<Property> MakeBool(bool_t value) { return std::make_shared<Property>(value); }
    static std::shared_ptr<Property> MakeSInt(sint_t value) { return std::make_shared<Property>(value); }
    static std::shared_ptr<Property> MakeUInt(uint_t value) { return std::make_shared<Property>(value); }
    static std::shared_ptr<Property> MakeReal(real_t value) { return std::make_shared<Property>(value); }
    static std::shared_ptr<Property> MakeString(const string_t& value) { return std::make_shared<Property>(value); }
    static std::shared_ptr<Property> MakeRaw(raw_t&& value) { return std::make_shared<Property>(std::move(value)); }

    // Vector/matrix factories: build the array-of-scalars representation in one call.
    static std::shared_ptr<Property> MakeFVec2(const glm::f32vec2& vec);
    static std::shared_ptr<Property> MakeFVec3(const glm::f32vec3& vec);
    static std::shared_ptr<Property> MakeFVec4(const glm::f32vec4& vec);
    static std::shared_ptr<Property> MakeFMat3x4(const glm::f32mat3x4& mat);
    static std::shared_ptr<Property> MakeUVec2(const glm::u32vec2& vec);
    static std::shared_ptr<Property> MakeUVec3(const glm::u32vec3& vec);
    static std::shared_ptr<Property> MakeUVec4(const glm::u32vec4& vec);

  public:
    // ToJSON writes version 2. FromJSON also reads unversioned legacy documents.
    // Both register external payloads in binaries. ParseJSON reads plain JSON.
    // Logical nesting is limited to 128 levels. ToJSON rejects cycles.
    static nlohmann::json ToJSON(const std::shared_ptr<Property>& property, std::map<std::shared_ptr<Property>, std::string>& binaries);
    static std::shared_ptr<Property> FromJSON(const nlohmann::json& node, std::map<std::shared_ptr<Property>, std::string>& binaries);
  };

  typedef std::shared_ptr<Property> SPtrProperty;
  typedef std::weak_ptr<Property> WPtrProperty;
  typedef std::unique_ptr<Property> UPtrProperty;

  std::shared_ptr<Property> ParseJSON(const nlohmann::json& node);

  std::shared_ptr<Property> CreateFMat3x4Property();
  std::shared_ptr<Property> CreateFVec4Property();
  std::shared_ptr<Property> CreateFVec3Property();
  std::shared_ptr<Property> CreateFVec2Property();
  std::shared_ptr<Property> CreateFloatProperty();
  std::shared_ptr<Property> CreateUVec4Property();
  std::shared_ptr<Property> CreateUVec3Property();
  std::shared_ptr<Property> CreateUVec2Property();
  std::shared_ptr<Property> CreateUIntProperty();
  std::shared_ptr<Property> CreateTextureProperty(std::pair<Raw*, uint32_t> raws,
    Format format, uint32_t size_x, uint32_t size_y, uint32_t size_z, uint32_t mipmap, uint32_t layers);
  std::shared_ptr<Property> CreateBufferProperty(Raw&& raw, uint32_t stride, uint32_t count);

  void SaveProperty(const std::string& directory, const std::string& name, const std::shared_ptr<Property>& root);
  std::shared_ptr<Property> LoadProperty(const std::string& directory, const std::string& name);

  namespace PropertyIO
  {
    std::streamsize CheckSize(uintmax_t size, uint64_t& remaining, const std::string& name);

    // LocalStorage keeps blobs beside the manifest. SaveProperty uses cache/ instead.
    void Save(const std::string& directory, const std::string& cache, const std::string& name, const SPtrProperty& root);
    SPtrProperty Load(const std::string& directory, const std::string& cache, const std::string& name);
  }
}
