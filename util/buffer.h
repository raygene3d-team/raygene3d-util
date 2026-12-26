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
#include "property.h"

namespace RayGene3D
{
  template<typename T>
  struct StructureBuffer
  {
  private:
    Raw _raw;

  public:
    size_t Stride() const { return sizeof(T); }
    size_t Length() const { return _raw.GetItems<T>().size(); }
    std::pair<uint8_t*, size_t> Bytes() { return _raw.AccessBytes(); }
    std::span<T> Items() { return _raw.AccessItems<T>(); }
    

  public:
    T& operator[](size_t index)
    {
      auto items = _raw.AccessItems<T>();
      if (index >= items.size()) throw std::out_of_range("StructureBuffer index exceeds length");
      return items[index];
    }
    T operator[](size_t index) const { return _raw.GetItem<T>(index); }
    void Set(std::pair<const T*, size_t> items, size_t offset = 0) { _raw.SetItems<T>(items, offset); }
    std::span<const T> Get(size_t offset = 0) const { return _raw.GetItems<T>(offset); }

  public:
    void Resize(size_t count, T value = {})
    { 
      auto raw = Raw(count, value);
      const auto items = _raw.GetItems<T>();
      raw.SetItems(items.first(std::min(items.size(), count)));
      std::swap(raw, _raw);
    }
    
  //public:
  //  Append(Raw raw) {}
  //  Raw Consume() {}

  //public:
  //  void Load(const char* name);
  //  void Save(const char* name);

  public:
    SPtrProperty Export() const
    {
      return Property::MakeObject({
          { "stride", std::make_shared<Property>(Property::uint_t(sizeof(T))) },
          { "length", std::make_shared<Property>(Property::uint_t(Length())) },
          { "binary", std::make_shared<Property>(Property::raw_t(_raw.GetBytes())) }
        });
    }

    void Import(SPtrProperty property);

  public:
    StructureBuffer(std::pair<const T*, size_t> items = {})
      : _raw(items)
    {}

  public:
    StructureBuffer(const StructureBuffer& buffer) = delete;
    StructureBuffer& operator=(const StructureBuffer& buffer) = delete;
    StructureBuffer(StructureBuffer&& buffer) noexcept
    {
      std::swap(_raw, buffer._raw);
    }
    StructureBuffer& operator=(StructureBuffer&& buffer) noexcept
    {
      std::swap(_raw, buffer._raw);
      return *this;
    }
    ~StructureBuffer() {}
  };
}