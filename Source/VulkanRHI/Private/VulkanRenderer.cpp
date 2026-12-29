/**
 * TODO:
 * -  Check if swap chain recreation could be optimized by not having to destroy
 *    all older objects everytime the windows is resized.
 */

#include "VulkanRenderer.h"

void Renderer::InitializeUniformBuffers()
{
  static constexpr vk::BufferUsageFlags usageFlags = {
    vk::BufferUsageFlagBits::eUniformBuffer
  };
  static constexpr vk::MemoryPropertyFlags memPropertyFlags = {
    vk::MemoryPropertyFlagBits::eHostVisible |
    vk::MemoryPropertyFlagBits::eHostCoherent
  };

  // Create both constant buffers.
  for (size_t i = 0; i < OE::VK::MAX_FRAMES_IN_FLIGHT; i++) {
    vk::raii::Buffer buffer = OE::VK::CreateBuffer(device, sizeof(UniformBufferObject), usageFlags);
#ifndef NDEBUG
    assert(buffer != nullptr && "[VulkanRHI] Assertion Failure: Failed to create constant buffer");
#endif
    uniformBuffers.emplace_back(std::move(buffer));
  }

  // Get memory requirements and get memory type index.
  vk::MemoryRequirements memReq       = uniformBuffers[0].getMemoryRequirements();
  uint32                 memTypeIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, memPropertyFlags);

  Debug::PrintLn("[Constant Buffer] Size: {}, Alignement: {}, Memory Type Index: {}", memReq.size, memReq.alignment, memTypeIndex);

  uint64 totalSize = 0; // Total required device memory size.
  // std::vector<uint32> offsets;       // Offset for each uniformBuffer.

  for (size_t i = 0; i < uniformBuffers.size(); i++) {
    uniformBuffersOffsets.push_back(OE::VK::AlignOffset(totalSize, memReq.alignment));
    Debug::PrintLn("[Alignement Push] Current total size, aligned to {}", totalSize, uniformBuffersOffsets.back());
    totalSize = uniformBuffersOffsets.back() + memReq.size;
  }

  Debug::PrintLn("Total required size for 2 constant buffers: {}", totalSize);

  // Allocate device memory and map memory
  hostVisibleDeviceMemory = OE::VK::AllocateDeviceMemory(device, totalSize, memTypeIndex);
  uniformBuffersMapped    = hostVisibleDeviceMemory.mapMemory(0, totalSize);

#ifndef NDEBUG
  assert(hostVisibleDeviceMemory != nullptr && "[VulkanRHI] Assertion Failure: Failed to create hostVisibleDeviceMemory");
  assert(uniformBuffersMapped != nullptr && "[VulkanRHI] Assertion Failure: Failed to map hostVisibleDeviceMemory");
#endif

  // Bind buffers
  for (size_t i = 0; i < uniformBuffers.size(); i++) {
    uniformBuffers[i].bindMemory(*hostVisibleDeviceMemory, uniformBuffersOffsets[i]);
  }
}

/**
 * Destroyed and creates a new swap chain.
 * Currently called when the window is being resized.
 */
void Renderer::RecreateSwapChain()
{
  device.waitIdle();
  swapChain.ImageViews().clear();
  swapChain.SwapChain() = nullptr;
  swapChain             = std::move(Optim::SwapChainResource(device, physicalDevice, surface, pWindow));
}

/**
 * Performs main initializations for Renderer members.
 * NOTE:
 *  GLM uses column-major layout, but Slang uses row-major like HLSL.
 *  Could transpose before updating the buffer data, I opted to update the
 *  slang compiler's settings to make matices layout as column-major to
 *  match glm's. This avoids extra transpose overhead on the host side.
 */
void Renderer::UpdateUniformBuffer(int32 index, const vk::Extent2D& imageExtent)
{
  static auto startTime   = std::chrono::high_resolution_clock::now();
  auto        currentTime = std::chrono::high_resolution_clock::now();
  float       time        = std::chrono::duration<float, std::chrono::seconds::period>(currentTime - startTime).count();

  UniformBufferObject cBuffer{};

  // Model rotates clockwise on the Z axis.
  cBuffer.model = glm::rotate(glm::mat4(1.0f), time * (glm::pi<float>() / 2), glm::vec3(0.0f, 0.0f, 1.0f));
  cBuffer.view  = glm::lookAt(glm::vec3(0.0f, 1.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
  cBuffer.proj  = glm::perspective(glm::radians(50.0f), static_cast<float>(imageExtent.width) / static_cast<float>(imageExtent.height), 0.1f, 100.0f);
  void* dst     = static_cast<std::byte*>(uniformBuffersMapped) + uniformBuffersOffsets[index];

  memcpy(dst, &cBuffer, sizeof(cBuffer));
}

/**
 *
 */
void Renderer::CreateBuffers(const std::span<OE::VK::ResourceCreateInfo> resourceCreateInfoList, const std::span<OE::VK::BufferHandle> fillHandlesList)
{
  using namespace OE::VK;
  
#ifndef NDEBUG
  assert(resourceCreateInfoList.size() == fillHandlesList.size() && "[VulkanRHI; class Renderer] Assertion Failure: Resource resourceCreateInfoList size is different from fillHandlesList size");
#endif

  // Could create a stack vector using VK_MAX_MEMORY_TYPES macro as well for outer vector.
  uint32_t memoryTypeCount = physicalDevice.getMemoryProperties().memoryTypeCount;

  std::vector<std::vector<BufferEntryCreationInfo>> memoryTypeGroups(memoryTypeCount);

  for (size_t i = 0; i < resourceCreateInfoList.size(); i++) {
    // Get default usage flags for resource type.
    vk::BufferUsageFlags usageFlags = GetResourceUsageFlags(resourceCreateInfoList[i].resourceType);

    vk::BufferCreateInfo bufferCreateInfo = {
      .size        = resourceCreateInfoList[i].dataSize,
      .usage       = usageFlags,
      .sharingMode = vk::SharingMode::eExclusive
    };

    // Create buffer
    // Get memory requirements
    // Get compatible memory type index.
    vk::raii::Buffer       buffer(device, bufferCreateInfo);
    vk::MemoryRequirements memReq          = buffer.getMemoryRequirements();
    uint32                 memoryTypeIndex = FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);

    // Create a BufferEntry creation info into the corresponding memory type index
    memoryTypeGroups[memoryTypeIndex].push_back(BufferEntryCreationInfo{
      .buffer          = std::move(buffer),
      .usage           = usageFlags,
      .createInfoIndex = i,
      .dataSize        = resourceCreateInfoList[i].dataSize,
      .pData           = resourceCreateInfoList[i].pData });
  } // for(size_t i = 0; i < resourceCreateInfoList.size(); i++)

  std::vector<BufferDataBindingInfo> bufferBindingsInfo;
  bufferBindingsInfo.reserve(64);

  /**
   * TODO:
   * For now we create a memory block even if another one with the memory type exists.
   *
   * Eventually, add logic to check if an already compatible memory block
   * exists and if there is enough space to add new objects.
   */
  for (size_t i = 0; i < memoryTypeGroups.size(); i++) {
    if (memoryTypeGroups[i].empty()) {
      continue;
    }

    MemoryBlockHandle memoryHandle = { .index = memoryBlocksPool.size() };

    uint32_t       memoryTypeIndex = i;
    vk::DeviceSize memoryBlockSize = 0;
    vk::DeviceSize memoryCursor    = 0;

    // Start filling the memory
    for (auto& info : memoryTypeGroups[i]) {
      vk::MemoryRequirements memReq = info.buffer.getMemoryRequirements();

      // Align memoryCursor
      memoryCursor = AlignOffset(memoryCursor, memReq.alignment);

      // Create entry
      BufferEntry entry = {
        .buffer       = std::move(info.buffer),
        .memoryHandle = memoryHandle,
        .offset       = memoryCursor,
        .size         = info.dataSize,
        .usage        = info.usage
      };

      // Debug::PrintLn("New buffer created at offset {} of size {}", entry.offset, entry.size);

      // Move cursor of size bytes
      memoryCursor += memReq.size;

      // Create a buffer handle.
      BufferHandle nextHandle = { .index = bufferEntriesPool.size() };

      // Add buffer entry
      bufferEntriesPool.push_back(std::move(entry));

      // Set the handle for the higher level objects to use
      // info.pBufferHandle->index = nextHandle.index;
      fillHandlesList[info.createInfoIndex] = nextHandle;

      // Create buffer data binding structure.
      BufferDataBindingInfo bindInfo = {
        .bufferHandle = nextHandle,
        .pData        = info.pData
      };

      // Push the binding to list
      bufferBindingsInfo.push_back(bindInfo);
    } // (auto& info : memoryTypeGroups[i])

    memoryBlockSize = (memoryCursor < 1024) ? 1024 : memoryCursor;

    vk::MemoryAllocateInfo memAllocInfo = {
      .allocationSize  = memoryBlockSize,
      .memoryTypeIndex = memoryTypeIndex
    };

    MemoryBlock memBlock = {
      .memory          = vk::raii::DeviceMemory(device, memAllocInfo),
      .capacity        = memoryBlockSize,
      .cursor          = memoryCursor,
      .memoryTypeIndex = memoryTypeIndex,
      .flags           = {},
      .mappedData      = nullptr
    };

    memoryBlocksPool.push_back(std::move(memBlock));

    // Debug::PrintLn("Creating DeviceMemory of index type {} block object of size: {}", memoryTypeIndex, memoryCursor);
  } // for (size_t i = 0; i < memoryTypeGroups.size(); i++)

  BindBuffersAndInitializeData(bufferBindingsInfo);
}
