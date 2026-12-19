#pragma once

#include "OpVkCommon/Minimal.h"

template <typename T>
inline constexpr size_t BinSize(const std::vector<T>& v) {
  return sizeof(T) * std::size(v);
}

template <typename T, size_t N>
inline constexpr size_t BinSize(const std::array<T, N>& v) {
  return sizeof(T) * std::size(v);
}

namespace OE::VK
{
  
struct DeviceMemoryHandle
{
  // Could eventually VkDeviceMemory object managed in another data
  // structure and replace this field with an index/id (eg. deviceMemoryIndex)
  vk::raii::DeviceMemory vkDeviceMemory;
  uint32                 size;    // Currently occupied size
  uint32                 maxSize; // Max size that can be allocated.
};

struct BufferHandle
{
  DeviceMemoryHandle* deviceMemoryHandle;
  uint32 offset;
  uint32 size;
};

/**
 * Allocate GPU memory of a given size using using a memory type index.
 */
[[nodiscard]]
vk::raii::DeviceMemory AllocateDeviceMemory(const vk::raii::Device& device, vk::DeviceSize allocationSize, uint32 memoryTypeIndex);

/**
 * Create a `vk::raii::Buffer` object.
 */
[[nodiscard]]
vk::raii::Buffer CreateBuffer(const vk::raii::Device& device, VkDeviceSize size, vk::BufferUsageFlags usageFlags, vk::SharingMode sharingMode = vk::SharingMode::eExclusive);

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
[[nodiscard]]
uint32 FindMemoryTypeIndex(const vk::raii::PhysicalDevice& physicalDevice, uint32 memoryTypeBits, vk::MemoryPropertyFlags memPropertyFlags); 

/**
 * Aligns an offset to respect its alignement,
 * 
 * @param startOffset The initial byte offset to start from.
 * @param alignement The desired offset.
 * 
 * Notes:
 * For example a start offset of 100 bytes with a desired alignement of 32 bytes
 * will return an aligned offset of 128 bytes.
 * 
 * ((100 + 32 - 1) / 32) * 32 = 128
 * 
 * A start offset of 0 will return 0.
 * ((0 + 32 - 1) / 32) * 32 = 0 
 */
inline VkDeviceSize AlignOffset(VkDeviceSize startOffset, VkDeviceSize alignment) {
    if (alignment <= 1) {
      return startOffset;
    }
    // The value of the divison should truncate the decimal returnes value as 
    // startOffset and alignement are of type uint64_t (VkDeviceSize). Could 
    // use a floor function if needed.  
    return ((startOffset + alignment - 1) / alignment) * alignment;
    // Since Vulkan alignments are powers of two, this is also:
    // (value + alignment - 1) & ~(alignment - 1)
}

} // namespace OE::VK