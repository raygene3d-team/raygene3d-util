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
#include "../../raygene3d-wrap/base.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <span>
#include <type_traits>
#include <utility>

#define GLM_FORCE_LEFT_HANDED
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_RADIANS

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/round.hpp>
#include <glm/gtc/packing.hpp>
#include <glm/gtx/component_wise.hpp>
#include <glm/gtx/hash.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <glm/gtx/polar_coordinates.hpp>


namespace RayGene3D
{

  //struct Vertex
  //{
  //  glm::f32vec3 pos{ 0.0f, 0.0f, 0.0f };
  //  float u{ 0.0f };
  //  glm::f32vec3 nrm{ 0.0f, 0.0f, 0.0f };
  //  float v{ 0.0f };
  //  glm::f32vec3 tgn{ 0.0f, 0.0f, 0.0f };
  //  float sign{ 0.0f };
  //};

  struct Vertex
  {
    glm::f32vec3 pos{ 0.0f, 0.0f, 0.0f };
    glm::u8vec4 col{ 0u, 0u, 0u, 0u };
    glm::f32vec3 nrm{ 0.0f, 0.0f, 0.0f };
    uint32_t msk{ uint32_t(-1) };
    glm::f32vec3 tng{ 0.0f, 0.0f, 0.0f };
    float sgn{ 0.0f };
    glm::f32vec2 tc0{ 0.0f, 0.0f };
    glm::f32vec2 tc1{ 0.0f, 0.0f };
  };

  //struct Vertex0
  //{
  //  glm::f32vec3 pos{ 0.0f, 0.0f, 0.0f };
  //  glm::u8vec4 col{ 0u, 0u, 0u, 0u };
  //};

  //struct Vertex1
  //{
  //  glm::f32vec3 nrm{ 0.0f, 0.0f, 0.0f };
  //  uint32_t msk{ 0u };
  //};

  //struct Vertex2
  //{
  //  glm::f32vec3 tng{ 0.0f, 0.0f, 0.0f };
  //  float sgn{ 0.0f };
  //};

  //struct Vertex3
  //{
  //  glm::f32vec2 tc0{ 0.0f, 0.0f };
  //  glm::f32vec2 tc1{ 0.0f, 0.0f };
  //};

  struct Triangle
  {
    glm::u32vec3 idx{ uint32_t(-1), uint32_t(-1) , uint32_t(-1) };
  };

  struct Instance
  {
    glm::f32mat3x4 transform;

    uint32_t aaam_layer{ uint32_t(-1) };
    uint32_t snno_layer{ uint32_t(-1) };
    uint32_t eeet_layer{ uint32_t(-1) };
    uint32_t mask_layer{ uint32_t(-1) };

    uint32_t vert_offset{ 0u };
    uint32_t vert_count{ 0u };
    uint32_t trng_offset{ 0u };
    uint32_t trng_count{ 0u };
    uint32_t mlet_offset{ 0u };
    uint32_t mlet_count{ 0u };
    uint32_t bbox_offset{ 0u };
    uint32_t bbox_count{ 0u };
    uint32_t vidx_offset{ 0u };
    uint32_t vidx_count{ 0u };
    uint32_t tidx_offset{ 0u };
    uint32_t tidx_count{ 0u };

    glm::f32vec3 aabb_min{ FLT_MAX, FLT_MAX, FLT_MAX };
    uint32_t index{ uint32_t(-1) };
    glm::f32vec3 aabb_max{-FLT_MAX,-FLT_MAX,-FLT_MAX };
    uint32_t atlas{ uint32_t(-1) };

    glm::f32vec3 bs_center{ 0.0f, 0.0f, 0.0f };
    float bs_raduis{ FLT_MAX };

    glm::f32vec4 fparam_0{ 0.0f, 0.0f, 0.0f, 0.0f };
    glm::f32vec4 fparam_1{ 0.0f, 0.0f, 0.0f, 0.0f };
    glm::f32vec4 fparam_2{ 0.0f, 0.0f, 0.0f, 0.0f };
    glm::f32vec4 fparam_3{ 0.0f, 0.0f, 0.0f, 0.0f };

    glm::u32vec4 uparam_0{ 0u, 0u, 0u, 0u };
    glm::u32vec4 uparam_1{ 0u, 0u, 0u, 0u };
  };

  struct Screen
  {
    uint32_t extent_x{ 0 };
    uint32_t extent_y{ 0 };
    uint32_t rnd_base{ 0 };
    uint32_t rnd_seed{ 0 };
  };

  struct Frustum
  {
    glm::f32mat4x4 view{ 1.0f };
    glm::f32mat4x4 proj{ 1.0f };
    glm::f32mat4x4 view_inv{ 1.0f };
    glm::f32mat4x4 proj_inv{ 1.0f };
  };

  struct Box
  {
    glm::f32vec3 min{ FLT_MAX, FLT_MAX, FLT_MAX };
    uint32_t offset{ uint32_t(-1) };
    glm::f32vec3 max{-FLT_MAX,-FLT_MAX,-FLT_MAX };
    uint32_t count{ 0 };
  };




  struct Meshlet
  {
    //uint32_t vert_offset : 24;
    //uint32_t vert_count : 8;
    //uint32_t trng_offset : 24;
    //uint32_t trng_count : 8;

    uint32_t vidx_offset;
    uint32_t vidx_count;
    uint32_t tidx_offset;
    uint32_t tidx_count;
  };

  struct Bone
  {
    glm::f32mat4x4 transform;
  };





  struct ReflectionProbeLevel
  {
    uint32_t level{ 0 };
    uint32_t size{ 0 };
    uint32_t dummy[62];
  };


  typedef std::pair<uint8_t*, size_t> ByteData;
  typedef std::pair<const uint8_t*, size_t> CByteData;

  template<typename T>
  concept RawItem = std::is_trivially_copyable_v<T> && !std::is_volatile_v<T>
    && alignof(T) <= alignof(std::max_align_t);

  class Raw
  {
  private:
    [[noreturn]] static void RangeError(const char* operation, size_t offset, size_t count, size_t capacity)
    {
      throw std::out_of_range(std::string("Raw::") + operation + " offset=" + std::to_string(offset)
        + " count=" + std::to_string(count) + " capacity=" + std::to_string(capacity));
    }

    // Returns the byte size of count items of T. Rejects overflow and unsupported types at compile time or runtime.
    template<RawItem T>
    static size_t BytesFor(size_t count)
    {
      if (count > std::numeric_limits<size_t>::max() / sizeof(T))
      {
        throw std::length_error("raw size overflow");
      }
      return count * sizeof(T);
    }

    // Typed operations require a complete sequence of T. Use bytes for mixed layouts.
    template<RawItem T>
    size_t Capacity() const
    {
      if (_size % sizeof(T) != 0)
        throw std::invalid_argument("Raw: byte size " + std::to_string(_size)
          + " is not divisible by item size " + std::to_string(sizeof(T)));
      return _size / sizeof(T);
    }

  public:
    Raw() noexcept = default;
    explicit Raw(size_t size) { Allocate(size); }
    explicit Raw(CByteData bytes)
    {
      if (bytes.second && !bytes.first)
        throw std::invalid_argument("Raw: null byte source");
      Allocate(bytes.second);
      SetBytes(bytes);
    }

    template<RawItem T>
    Raw(size_t count, const T& value)
    {
      Allocate(BytesFor<T>(count));
      std::fill_n(reinterpret_cast<T*>(_data.get()), count, value);
    }

    template<RawItem T>
    explicit Raw(const std::pair<const T*, size_t>& items)
    {
      if (items.second > 0u && items.first == nullptr)
      {
        throw std::invalid_argument("raw: null items");
      }
      Allocate(BytesFor<T>(items.second));
      SetItems(items);
    }

    Raw(const Raw&) = delete;
    Raw& operator=(const Raw&) = delete;

    Raw(Raw&& other) noexcept
      : _data(std::move(other._data))
      , _size(std::exchange(other._size, 0u))
    {}

    Raw& operator=(Raw&& other) noexcept
    {
      if (this != &other)
      {
        _data = std::move(other._data);
        _size = std::exchange(other._size, 0u);
      }
      return *this;
    }

    ~Raw() = default;

    uint8_t* Data() noexcept { return _data.get(); }
    const uint8_t* Data() const noexcept { return _data.get(); }
    size_t Size() const noexcept { return _size; }
    bool Empty() const noexcept { return _size == 0u; }

    void Allocate(size_t size)
    {
      if (_data != nullptr)
      {
        throw std::logic_error("raw already allocated");
      }

      if (size > 0u)
      {
        _data.reset(new uint8_t[size]);
        _size = size;
      }
    }

    void Free() noexcept
    {
      _data.reset();
      _size = 0u;
    }

    void SetBytes(CByteData bytes, size_t offset = 0u)
    {
      if (offset > _size || bytes.second > _size - offset)
      {
        RangeError("SetBytes", offset, bytes.second, _size);
      }

      if (bytes.second > 0u)
      {
        if (bytes.first == nullptr)
        {
          throw std::invalid_argument("set bytes failed: null source");
        }
        std::memmove(_data.get() + offset, bytes.first, bytes.second);
      }
    }

    CByteData GetBytes(size_t offset = 0u) const
    {
      if (offset > _size)
      {
        RangeError("GetBytes", offset, 0, _size);
      }

      return { _data.get() + offset, _size - offset };
    }

    ByteData AccessBytes(size_t offset = 0u)
    {
      if (offset > _size)
      {
        RangeError("AccessBytes", offset, 0, _size);
      }

      return { _data.get() + offset, _size - offset };
    }

    template<RawItem T>
    void SetItems(std::pair<const T*, size_t> items, size_t offset = 0u)
    {
      const size_t capacity = Capacity<T>();
      if (offset > capacity || items.second > capacity - offset)
      {
        RangeError("SetItems", offset, items.second, capacity);
      }

      if (items.second > 0u)
      {
        if (items.first == nullptr)
        {
          throw std::invalid_argument("set items failed: null source");
        }
        std::memmove(_data.get() + offset * sizeof(T), items.first, items.second * sizeof(T));
      }
    }

    // Copy directly from a span returned by GetItems().
    template<RawItem T, size_t Extent>
    void SetItems(std::span<const T, Extent> items, size_t offset = 0u)
    {
      SetItems<T>({ items.data(), items.size() }, offset);
    }

    // Views borrow storage. Use only for live, compatible T objects and discard
    // before freeing or replacing storage. An end offset yields an empty view.
    template<RawItem T = uint8_t>
    std::span<const T> GetItems(size_t offset = 0u) const
    {
      const size_t capacity = Capacity<T>();
      if (offset > capacity)
      {
        RangeError("GetItems", offset, 0, capacity);
      }

      return { reinterpret_cast<const T*>(_data.get()) + offset, capacity - offset };
    }

    template<RawItem T>
    void SetItem(const T& item, size_t index)
    {
      const size_t capacity = Capacity<T>();
      if (index >= capacity)
      {
        RangeError("SetItem", index, 1, capacity);
      }

      std::memmove(_data.get() + index * sizeof(T), std::addressof(item), sizeof(T));
    }

    // Returned by value to avoid strict-aliasing and alignment UB
    template<RawItem T>
    T GetItem(size_t index) const
    {
      const size_t capacity = Capacity<T>();
      if (index >= capacity)
      {
        RangeError("GetItem", index, 1, capacity);
      }

      T item;
      std::memcpy(std::addressof(item), _data.get() + index * sizeof(T), sizeof(T));
      return item;
    }

    template<RawItem T = uint8_t>
    std::span<T> AccessItems(size_t offset = 0u)
    {
      const size_t capacity = Capacity<T>();
      if (offset > capacity)
      {
        RangeError("AccessItems", offset, 0, capacity);
      }

      return { reinterpret_cast<T*>(_data.get()) + offset, capacity - offset };
    }

  private:
    std::unique_ptr<uint8_t[]> _data;
    size_t _size{ 0u };
  };


}
