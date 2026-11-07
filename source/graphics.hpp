#pragma once

#include <cstddef>

#include <vulkan/vulkan_core.h>

#include <vk_mem_alloc.h>

// Small reusable wrappers over the repetitive Vulkan code (buffers, shader
// modules). Everything specific to a particular lab lives in application.cpp.

namespace graphics {

struct Buffer {
	VkBuffer handle = VK_NULL_HANDLE;
	VmaAllocation allocation = nullptr;
	void* mapped = nullptr;
	size_t size = 0;
};

// Allocates a buffer in memory that is visible both to the CPU and the GPU and
// keeps it permanently mapped. Used for uniform data and staging uploads;
// immutable geometry is allocated with createDeviceLocalBuffer.
bool createHostVisibleBuffer(size_t size, VkBufferUsageFlags usage, Buffer& out_buffer);

// Copies `size` bytes into an already created host visible buffer at `offset`.
void writeBuffer(const Buffer& buffer, const void* data, size_t size, size_t offset = 0);

void destroyBuffer(Buffer& buffer);

// Uploads immutable geometry through a staging buffer to device-local memory.
bool createDeviceLocalBuffer(const void* data, size_t size, VkBufferUsageFlags usage,
                             Buffer& out_buffer);

struct Texture {
	VkImage image = VK_NULL_HANDLE;
	VmaAllocation allocation = nullptr;
	VkImageView view = VK_NULL_HANDLE;
	VkSampler sampler = VK_NULL_HANDLE;
};

// Colour maps use sRGB; specular masks contain linear data.
bool loadTexture(const char* path, Texture& out_texture, bool srgb = true);
void destroyTexture(Texture& texture);

// Reads a compiled SPIR-V file (*.spv) and creates a shader module out of it.
// The path is relative to the working directory, which must be the project root.
VkShaderModule loadShaderModule(const char* path);

} // namespace graphics
