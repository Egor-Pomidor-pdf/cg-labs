#include "graphics.hpp"

#include <cstring>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <vector>

#include "graphics_internal.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"

namespace graphics {

bool createHostVisibleBuffer(size_t size, VkBufferUsageFlags usage, Buffer& out_buffer) {
	auto& context = internal::context;

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = size,
		.usage = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	const VmaAllocationCreateInfo allocation_info = {
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
		         VMA_ALLOCATION_CREATE_MAPPED_BIT,
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	VmaAllocationInfo allocation = {};
	if (vmaCreateBuffer(context.allocator, &buffer_info, &allocation_info,
	                    &out_buffer.handle, &out_buffer.allocation, &allocation) != VK_SUCCESS) {
		std::cerr << "Failed to allocate and create Vulkan buffer\n";
		return false;
	}

	out_buffer.mapped = allocation.pMappedData;
	out_buffer.size = size;

	return true;
}

void writeBuffer(const Buffer& buffer, const void* data, size_t size, size_t offset) {
	if (buffer.mapped == nullptr || offset > buffer.size || size > buffer.size - offset) {
		return;
	}

	std::memcpy(static_cast<char*>(buffer.mapped) + offset, data, size);

	// Makes the write visible to the GPU if the memory is not host coherent.
	vmaFlushAllocation(internal::context.allocator, buffer.allocation, offset, size);
}

void destroyBuffer(Buffer& buffer) {
	if (buffer.handle == VK_NULL_HANDLE) {
		return;
	}

	vmaDestroyBuffer(internal::context.allocator, buffer.handle, buffer.allocation);

	buffer.handle = VK_NULL_HANDLE;
	buffer.allocation = nullptr;
	buffer.mapped = nullptr;
	buffer.size = 0;
}

namespace {

// Загрузка ресурсов выполняется один раз, до начала кадров. Отдельный пул
// позволяет дождаться копирования и сразу освободить staging-буфер.
bool beginUpload(VkCommandPool& pool, VkCommandBuffer& cmd) {
	auto& context = internal::context;
	const VkCommandPoolCreateInfo pool_info = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
		.queueFamilyIndex = context.graphics_queue_index,
	};
	if (vkCreateCommandPool(context.device, &pool_info, nullptr, &pool) != VK_SUCCESS)
		return false;
	const VkCommandBufferAllocateInfo allocation = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandPool = pool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
		.commandBufferCount = 1,
	};
	if (vkAllocateCommandBuffers(context.device, &allocation, &cmd) != VK_SUCCESS)
		return false;
	const VkCommandBufferBeginInfo begin = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
		.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
	};
	return vkBeginCommandBuffer(cmd, &begin) == VK_SUCCESS;
}

bool finishUpload(VkCommandBuffer cmd) {
	auto& context = internal::context;
	if (vkEndCommandBuffer(cmd) != VK_SUCCESS)
		return false;
	const VkSubmitInfo submit = {
		.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
		.commandBufferCount = 1,
		.pCommandBuffers = &cmd,
	};
	if (vkQueueSubmit(context.graphics_queue, 1, &submit, VK_NULL_HANDLE) != VK_SUCCESS)
		return false;
	return vkQueueWaitIdle(context.graphics_queue) == VK_SUCCESS;
}

} // namespace

bool createDeviceLocalBuffer(const void* data, size_t size, VkBufferUsageFlags usage,
                             Buffer& out_buffer) {
	auto& context = internal::context;
	Buffer staging;
	if (!createHostVisibleBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, staging))
		return false;
	writeBuffer(staging, data, size);

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = size,
		.usage = usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	const VmaAllocationCreateInfo allocation = {
		.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
		.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
	};
	bool ok = vmaCreateBuffer(context.allocator, &buffer_info, &allocation,
	                          &out_buffer.handle, &out_buffer.allocation, nullptr) == VK_SUCCESS;
	VkCommandPool pool = VK_NULL_HANDLE;
	VkCommandBuffer cmd = VK_NULL_HANDLE;
	if (ok) {
		out_buffer.size = size;
		ok = beginUpload(pool, cmd);
	}
	if (ok) {
		const VkBufferCopy copy = {.size = size};
		vkCmdCopyBuffer(cmd, staging.handle, out_buffer.handle, 1, &copy);
		const VkBufferMemoryBarrier barrier = {
			.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
			.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT,
			.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.buffer = out_buffer.handle,
			.size = size,
		};
		vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
		                     VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 0, nullptr, 1, &barrier, 0, nullptr);
		ok = finishUpload(cmd);
	}
	vkDestroyCommandPool(context.device, pool, nullptr);
	destroyBuffer(staging);
	if (!ok) {
		std::cerr << "Failed to upload geometry to GPU\n";
		destroyBuffer(out_buffer);
	}
	return ok;
}

bool loadTexture(const char* path, Texture& out_texture, bool srgb) {
	auto& context = internal::context;
	int width = 0, height = 0, channels = 0;
	stbi_uc* pixels = stbi_load(path, &width, &height, &channels, STBI_rgb_alpha);
	if (pixels == nullptr) {
		std::cerr << "Failed to load texture " << path << ": " << stbi_failure_reason() << '\n';
		return false;
	}
	const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
	Buffer staging;
	bool ok = createHostVisibleBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, staging);
	if (ok)
		writeBuffer(staging, pixels, size);
	stbi_image_free(pixels);

	// sRGB переводится в линейный цвет при выборке, до расчёта освещения.
	const VkImageCreateInfo image_info = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
		.imageType = VK_IMAGE_TYPE_2D,
		.format = srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
		.extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1},
		.mipLevels = 1,
		.arrayLayers = 1,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.tiling = VK_IMAGE_TILING_OPTIMAL,
		.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
	};
	const VmaAllocationCreateInfo allocation = {
		.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
		.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
	};
	if (ok)
		ok = vmaCreateImage(context.allocator, &image_info, &allocation,
		                    &out_texture.image, &out_texture.allocation, nullptr) == VK_SUCCESS;
	VkCommandPool pool = VK_NULL_HANDLE;
	VkCommandBuffer cmd = VK_NULL_HANDLE;
	if (ok)
		ok = beginUpload(pool, cmd);
	if (ok) {
		VkImageMemoryBarrier barrier = {
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
			.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
			.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.image = out_texture.image,
			.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
		};
		vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
		                     VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
		const VkBufferImageCopy copy = {
			.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
			.imageExtent = image_info.extent,
		};
		vkCmdCopyBufferToImage(cmd, staging.handle, out_texture.image,
		                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
		barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
		                     VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
		ok = finishUpload(cmd);
	}
	vkDestroyCommandPool(context.device, pool, nullptr);
	destroyBuffer(staging);

	const VkImageViewCreateInfo view_info = {
		.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
		.image = out_texture.image,
		.viewType = VK_IMAGE_VIEW_TYPE_2D,
		.format = image_info.format,
		.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
	};
	if (ok)
		ok = vkCreateImageView(context.device, &view_info, nullptr, &out_texture.view) == VK_SUCCESS;
	const VkSamplerCreateInfo sampler_info = {
		.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
		.magFilter = VK_FILTER_LINEAR,
		.minFilter = VK_FILTER_LINEAR,
		.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
		.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
		.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
	};
	if (ok)
		ok = vkCreateSampler(context.device, &sampler_info, nullptr, &out_texture.sampler) == VK_SUCCESS;
	if (!ok) {
		std::cerr << "Failed to upload texture " << path << '\n';
		destroyTexture(out_texture);
	}
	return ok;
}

void destroyTexture(Texture& texture) {
	auto& context = internal::context;
	vkDestroySampler(context.device, texture.sampler, nullptr);
	vkDestroyImageView(context.device, texture.view, nullptr);
	if (texture.image != VK_NULL_HANDLE)
		vmaDestroyImage(context.allocator, texture.image, texture.allocation);
	texture = {};
}

VkShaderModule loadShaderModule(const char* path) {
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	if (!file.is_open()) {
		std::cerr << "Failed to open shader file " << path
		          << " (is the working directory set to the project root?)\n";
		return VK_NULL_HANDLE;
	}

	const std::streamsize size = file.tellg();
	if (size <= 0 || (size % 4) != 0) {
		std::cerr << "Shader file " << path << " has an invalid size for SPIR-V\n";
		return VK_NULL_HANDLE;
	}

	std::vector<uint32_t> code(static_cast<size_t>(size) / sizeof(uint32_t));
	file.seekg(0);
	file.read(reinterpret_cast<char*>(code.data()), size);
	file.close();

	const VkShaderModuleCreateInfo shader_module = {
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = static_cast<size_t>(size),
		.pCode = code.data(),
	};

	VkShaderModule result = VK_NULL_HANDLE;
	if (vkCreateShaderModule(internal::context.device, &shader_module, nullptr,
	                         &result) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan shader module from " << path << '\n';
		return VK_NULL_HANDLE;
	}

	return result;
}

} // namespace graphics
