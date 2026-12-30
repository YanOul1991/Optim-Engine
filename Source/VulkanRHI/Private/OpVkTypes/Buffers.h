#pragma once

#include "OpVkCommon/Minimal.h"

#include <span>
#include <vector>

template <typename T>
constexpr size_t BinSize(const std::vector<T>& v)
{
  return sizeof(T) * std::size(v);
}

template <typename T, size_t N>
constexpr size_t BinSize(const std::array<T, N>& v)
{
  return sizeof(T) * std::size(v);
}

constexpr size_t INVALID_INDEX = UINT64_MAX;

namespace OE::VK
{

/**
 * A handle to a memory block object.
 */
struct MemoryBlockHandle
{
  uint64_t index = UINT64_MAX;
};

/**
 * A handle to a buffer object.
 */
struct BufferHandle
{
  uint64_t index = UINT64_MAX;
};

/**
 * Higher level description the data type referenced by a buffer.
 */
enum class EBufferResourceType
{
  Null,
  Vertices,
  Indices,
  ConstantBuffer
};

/**
 * Structure providing higher level description of a buffer creation.
 *
 * Fields:
 *
 * pBufferHandle:
 *  A pointer to a buffer handle to be filled/set internally. Cannot be nullptr.
 *
 * pData:
 *  A pointer to the data for the buffer. Can be set to null for example for constant buffers.
 *
 * dataSize:
 *  The size of the data in bytes, must be defined even if pData is null.
 *
 * resourceType:
 *  The type of the resource.
 *
 * NOTES:
 *  Could add data alignement, but its internally decided by Vulkan.
 */
struct ResourceCreateInfo
{
  size_t              fillHandleIndex = INVALID_INDEX;
  void*               pData           = nullptr;
  VkDeviceSize        dataSize        = 0;
  EBufferResourceType resourceType    = EBufferResourceType::Null;
};

/**
 * Structure containing info about an allocated `vk::raii::DeviceMemory` object.
 */
struct MemoryBlock
{
  vk::raii::DeviceMemory memory          = nullptr;    // VkDeviceMemory handle object
  VkDeviceSize           capacity        = 0;          // Maximum size of the buffer
  VkDeviceSize           cursor          = 0;          // next free byte (bump/linear)
  uint32_t               memoryTypeIndex = UINT32_MAX; // Index of the memory type
  VkMemoryPropertyFlags  flags           = {};         // Properties of the memory block
  void*                  mappedData      = nullptr;    // non-null if persistently mapped
};

/**
 * Structure containing info about an allocated `vk::raii::Buffer` object.
 */
struct BufferEntry
{
  vk::raii::Buffer     buffer       = nullptr; // VkBuffer handle object
  MemoryBlockHandle    memoryHandle = {};      // Handle to the MemoryBlock where the buffer's data is contained
  VkDeviceSize         offset       = 0;       // offset inside `block.memory`
  VkDeviceSize         size         = 0;       // Size of the data
  vk::BufferUsageFlags usage        = {};      // Usage of the buffer
};

struct BufferSlice
{
  BufferHandle   buffer = {};
  vk::DeviceSize size   = UINT64_MAX;
  vk::DeviceSize offset = UINT64_MAX;
};

struct BufferEntryCreationInfo
{
  vk::raii::Buffer     buffer          = nullptr;
  vk::BufferUsageFlags usage           = {};
  size_t               createInfoIndex = INVALID_INDEX;
  size_t               dataSize        = 0;
  void*                pData           = nullptr;
};

/**
 * Structure used to bind a buffer with data.
 * Only need a buffer handle and a pointer to the data, as the buffer entry
 * is already aware the device memory block its bound to, the size of the data,
 * its own offset etc.
 */
struct BufferDataBindingInfo
{
  BufferHandle bufferHandle = {};
  void*        pData        = nullptr;
};

/**
 * Allocate GPU memory of a given size using using a memory type index.
 */
[[deprecated]]
vk::raii::DeviceMemory AllocateDeviceMemory(const vk::raii::Device& device, vk::DeviceSize allocationSize, uint32 memoryTypeIndex);

/**
 * Create a `vk::raii::Buffer` object.
 */
[[deprecated]]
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
constexpr VkDeviceSize AlignOffset(VkDeviceSize startOffset, VkDeviceSize alignment)
{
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

/**
 * Get default usage flags for a resource type
 */
constexpr vk::BufferUsageFlags GetResourceUsageFlags(OE::VK::EBufferResourceType type)
{
  using TYPE = OE::VK::EBufferResourceType;
  using BITS = vk::BufferUsageFlagBits;

  switch (type) {
  case TYPE::Vertices      : return BITS::eVertexBuffer | BITS::eTransferDst;
  case TYPE::Indices       : return BITS::eIndexBuffer | BITS::eTransferDst;
  case TYPE::ConstantBuffer: return BITS::eUniformBuffer;
  default                  : return vk::BufferUsageFlags{};
  }
}

/**
 * Get default memory property flags for a resource type
 */
constexpr vk::MemoryPropertyFlags GetResourceMemoryProperties(OE::VK::EBufferResourceType type)
{
  using TYPE = OE::VK::EBufferResourceType;
  using BITS = vk::MemoryPropertyFlagBits;

  switch (type) {
  case TYPE::Vertices      : return BITS::eDeviceLocal;
  case TYPE::Indices       : return BITS::eDeviceLocal;
  case TYPE::ConstantBuffer: return BITS::eHostVisible | BITS::eHostCoherent;
  default                  : return vk::MemoryPropertyFlags{};
  }
}

} // namespace OE::VK