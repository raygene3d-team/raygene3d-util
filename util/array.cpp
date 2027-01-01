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

#include "array.h"


#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <stb/stb_image_resize.h>

#define TINYEXR_IMPLEMENTATION
#include <tinyexr/tinyexr.h>

#include "../../raygene3d-wrap/handle.h"

namespace RayGene3D
{
  void ResizeLDR(const glm::u8vec4* src_texels, uint32_t src_size_x, uint32_t src_size_y,
    glm::u8vec4* dst_texels, uint32_t dst_size_x, uint32_t dst_size_y, bool srgb)
  {
    if (srgb)
    {
      stbir_resize_uint8_srgb(reinterpret_cast<const uint8_t*>(src_texels), src_size_x, src_size_y, 0, 
        reinterpret_cast<uint8_t*>(dst_texels), dst_size_x, dst_size_y, 0, 4, 3, 0);
    }
    else
    {
      stbir_resize_uint8(reinterpret_cast<const uint8_t*>(src_texels), src_size_x, src_size_y, 0,
        reinterpret_cast<uint8_t*>(dst_texels), dst_size_x, dst_size_y, 0, 4);
    }
  }

  void ResizeHDR(const glm::f32vec4* src_texels, uint32_t src_size_x, uint32_t src_size_y,
    glm::f32vec4* dst_texels, uint32_t dst_size_x, uint32_t dst_size_y, float /*exp*/)
  {
    stbir_resize_float(reinterpret_cast<const float*>(src_texels), src_size_x, src_size_y, 0,
      reinterpret_cast<float*>(dst_texels), dst_size_x, dst_size_y, 0, 4);
  }

  void TextureArrayLDR::Load(const char* name, size_t layer, size_t level)
  {
    if (layer >= _layers || level >= _levels)
      throw std::out_of_range("texture layer or mip level out of range");
    auto dst = Items(Offset(layer, level));
    auto src_size_x = 0;
    auto src_size_y = 0;
    using STBImageHandle = UniqueHandle<unsigned char*, stbi_image_free>;
    STBImageHandle src_texels(stbi_load(name, &src_size_x, &src_size_y, nullptr, STBI_rgb_alpha));
    if (!src_texels)
      throw std::runtime_error("failed to load LDR texture");

    auto dst_size_x = Mip(_size_x, level);
    auto dst_size_y = Mip(_size_y, level);
    auto dst_stride = 4;
    auto dst_texels = reinterpret_cast<uint8_t*>(dst.data());

    if (_format == Format::FORMAT_R8G8B8A8_SRGB)
    {
      stbir_resize_uint8_srgb(src_texels.get(), src_size_x, src_size_y, 0, dst_texels, dst_size_x, dst_size_y, 0, dst_stride, 3, 0);
    }
    else
    {
      stbir_resize_uint8(src_texels.get(), src_size_x, src_size_y, 0, dst_texels, dst_size_x, dst_size_y, 0, dst_stride);
    }


   }

  void TextureArrayLDR::Save(const char* name, size_t layer, size_t level) const
  {
    const auto ext = ExtractExtension(name);
    const auto size_x = Mip(_size_x, level);
    const auto size_y = Mip(_size_y, level);
    const auto texels = Get(layer, level).data();
    const auto stride = Stride(_format);

    if (ext == "png") stbi_write_png(name, size_x, size_y, 4, texels, stride * size_x); else
    if (ext == "jpg") stbi_write_jpg(name, size_x, size_y, 4, texels, 90); else
    if (ext == "tga") stbi_write_tga(name, size_x, size_y, 4, texels); else
    if (ext == "bmp") stbi_write_bmp(name, size_x, size_y, 4, texels);
  }

  SPtrProperty TextureArrayLDR::Export() const
  {
        return Property::MakeObject({
        { "format", Property::MakeUInt(uint32_t(_format)) },
        { "size_x", Property::MakeUInt(_size_x) },
        { "size_y", Property::MakeUInt(_size_y) },
        { "levels", Property::MakeUInt(uint32_t(_levels)) },
        { "layers", Property::MakeUInt(uint32_t(_layers)) },
        { "binary", Property::MakeRaw(Property::raw_t(_raw.GetBytes())) }
      });
  }

  void TextureArrayLDR::Import(SPtrProperty)
  {
  }



  void TextureArrayHDR::Load(const char* name, size_t layer, size_t level)
  {
    if (layer >= _layers || level >= _levels)
      throw std::out_of_range("texture layer or mip level out of range");
    auto dst = Items(Offset(layer, level));
    auto src_size_x = 0;
    auto src_size_y = 0;
    using EXRImageHandle = UniqueHandle<float*, std::free>;
    float* data = nullptr;
    if (LoadEXR(&data, &src_size_x, &src_size_y, name, nullptr) != TINYEXR_SUCCESS || !data)
      throw std::runtime_error("failed to load HDR texture");
    EXRImageHandle src_texels(data);

    auto dst_size_x = Mip(_size_x, level);
    auto dst_size_y = Mip(_size_y, level);
    auto dst_stride = 4;
    auto dst_texels = reinterpret_cast<float*>(dst.data());
    stbir_resize_float(src_texels.get(), src_size_x, src_size_y, 0, dst_texels, dst_size_x, dst_size_y, 0, dst_stride);


  }

  void TextureArrayHDR::Save(const char* name, size_t layer, size_t level) const
  {
    const auto size_x = Mip(_size_x, level);
    const auto size_y = Mip(_size_y, level);
    const auto texels = reinterpret_cast<const float*>(Get(layer, level).data());

    SaveEXR(texels, size_x, size_y, 4, 0, name, nullptr);
  }

  SPtrProperty TextureArrayHDR::Export() const
  {
    return Property::MakeObject({
        { "format", std::make_shared<Property>(Property::uint_t(_format)) },
        { "size_x", std::make_shared<Property>(Property::uint_t(_size_x)) },
        { "size_y", std::make_shared<Property>(Property::uint_t(_size_y)) },
        { "levels", std::make_shared<Property>(Property::uint_t(_levels)) },
        { "layers", std::make_shared<Property>(Property::uint_t(_layers)) },
        { "binary", std::make_shared<Property>(Property::raw_t(_raw.GetBytes())) }
      });
  }

  void TextureArrayHDR::Import(SPtrProperty)
  {

  }
}