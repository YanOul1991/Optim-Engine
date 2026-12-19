#include "OpVkTypes/Buffers.h"

/**
 * Allocate GPU memory.
 */
vk::raii::DeviceMemory OE::VK::AllocateDeviceMemory(const vk::raii::Device& device, vk::DeviceSize allocationSize, uint32 memoryTypeIndex)
{
    vk::MemoryAllocateInfo memAllocInfo{
    .allocationSize  = allocationSize,
    .memoryTypeIndex = memoryTypeIndex 
  };

  return vk::raii::DeviceMemory(device, memAllocInfo);
}

/**
 * Create a `vk::raii::Buffer` object.
 */
vk::raii::Buffer OE::VK::CreateBuffer(const vk::raii::Device& device, VkDeviceSize size, vk::BufferUsageFlags usageFlags, vk::SharingMode sharingMode)
{
  // Buffer creation struct
  vk::BufferCreateInfo bufferCreateInfo{
    .size        = size,
    .usage       = usageFlags,
    .sharingMode = sharingMode
  };
  
  // Create buffer handle
  return vk::raii::Buffer(device, bufferCreateInfo);
}

/**
 * Finds the most appropriate memory type for a VkBuffer object and returns the index of the memory type.
 * Does not make any allocation only returns the index of the memory type on a designated
 * physical device.
 * 
 * @param physialDevice    The physical device where the memory will allocated.
 * @param memoryTypeBits   The bitmask of a VkBuffer object representing its supported type indices.
 * @param memPropertyFlags The desired properties of the memory (eg. device local).  
 * 
 * Notes:
 * Call `vk::raii::Buffer::getMemoryRequirements()` to get a buffer's requirement.
 */
uint32 OE::VK::FindMemoryTypeIndex(const vk::raii::PhysicalDevice& physicalDevice, uint32 bufferMemTypeBits, vk::MemoryPropertyFlags memPropertyFlags)
{
  vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();
  for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
    if ((bufferMemTypeBits & (1u << i)) && (memProperties.memoryTypes[i].propertyFlags & memPropertyFlags) == memPropertyFlags) {
      return i;
    }
  }
  return ~0U; // For now return ~0U to indicate invalid index.
}
