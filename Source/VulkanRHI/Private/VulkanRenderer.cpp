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

  // Create a designated constant buffer for each frame in flight.
  for (size_t i = 0; i < OE::VK::MAX_FRAMES_IN_FLIGHT; i++) {
    vk::BufferCreateInfo createInfo = {
      .size = sizeof(UniformBufferObject),
      .usage = usageFlags,
      .sharingMode = vk::SharingMode::eExclusive
    };

    uniformBuffers.emplace_back(vk::raii::Buffer(device, createInfo));

    assert(uniformBuffers.back() != nullptr && "Failed to create constant buffer");
  }

  // Get memory requirements and get memory type index.
  vk::MemoryRequirements memReq       = uniformBuffers[0].getMemoryRequirements();
  uint32                 memTypeIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, memPropertyFlags);

  // Debug::PrintLn("[Constant Buffer] Size: {}, Alignement: {}, Memory Type Index: {}", memReq.size, memReq.alignment, memTypeIndex);

  uint64 totalSize = 0;

  for (size_t i = 0; i < uniformBuffers.size(); i++) {
    uniformBuffersOffsets.push_back(OE::VK::AlignOffset(totalSize, memReq.alignment));
    // Debug::PrintLn("[Alignement Push] Current total size, aligned to {}", totalSize, uniformBuffersOffsets.back());
    totalSize = uniformBuffersOffsets.back() + memReq.size;
  }

  // Debug::PrintLn("Total required size for 2 constant buffers: {}", totalSize);

  // Allocate and map device memory
  vk::MemoryAllocateInfo memoryAllocateInfo = {
    .allocationSize  = totalSize,
    .memoryTypeIndex = memTypeIndex
  };
  
  // hostVisibleDeviceMemory = OE::VK::AllocateDeviceMemory(device, totalSize, memTypeIndex);
  hostVisibleDeviceMemory = vk::raii::DeviceMemory(device, memoryAllocateInfo);
  uniformBuffersMapped    = hostVisibleDeviceMemory.mapMemory(0, totalSize);

  assert(hostVisibleDeviceMemory != nullptr && "[VulkanRHI] Assertion Failure: Failed to create hostVisibleDeviceMemory");
  assert(uniformBuffersMapped != nullptr && "[VulkanRHI] Assertion Failure: Failed to map hostVisibleDeviceMemory");

  // Bind buffers to their designated offsets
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
 * Creates buffers and fills in a list of handles.
 */
void Renderer::CreateBuffers(const std::span<OE::VK::ResourceCreateInfo> resourceCreateInfoList, const std::span<OE::VK::BufferHandle> fillHandlesList)
{
  using namespace OE::VK;
  uint32_t memoryTypeCount = physicalDevice.getMemoryProperties().memoryTypeCount;

#ifndef NDEBUG
  assert(memoryTypeCount <= VK_MAX_MEMORY_TYPES && "[VulkanRHI; class Renderer] Assertion Failure: Current physical device memory type count is greater than VK_MAX_MEMORY_TYPES");
#endif

  std::vector<std::vector<BufferEntryCreationInfo>> memoryTypeGroups(memoryTypeCount);

  for (const ResourceCreateInfo& resourceInfo : resourceCreateInfoList) {
    // Get default usage flags for resource type.
    vk::BufferUsageFlags    usageFlags       = OE::VK::GetResourceUsageFlags(resourceInfo.resourceType);
    vk::MemoryPropertyFlags memoryProperties = OE::VK::GetResourceMemoryProperties(resourceInfo.resourceType);

    vk::BufferCreateInfo bufferCreateInfo = {
      .size        = resourceInfo.dataSize,
      .usage       = usageFlags,
      .sharingMode = vk::SharingMode::eExclusive
    };

    // Create buffer
    // Get memory requirements
    // Get compatible memory type index.
    vk::raii::Buffer       buffer(device, bufferCreateInfo);
    vk::MemoryRequirements memReq          = buffer.getMemoryRequirements();
    uint32                 memoryTypeIndex = FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, memoryProperties);

    // Create a BufferEntry creation info into the corresponding memory type index
    BufferEntryCreationInfo createInfo = {
      .buffer          = std::move(buffer),
      .usage           = usageFlags,
      .createInfoIndex = resourceInfo.fillHandleIndex,
      .dataSize        = resourceInfo.dataSize,
      .pData           = resourceInfo.pData
    };

    memoryTypeGroups[memoryTypeIndex].push_back(std::move(createInfo));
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
    for (BufferEntryCreationInfo& info : memoryTypeGroups[i]) {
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
  } // for (size_t i = 0; i < memoryTypeGroups.size(); i++)

  BindBuffersAndInitializeData(bufferBindingsInfo);
}
/**
 * Binds buffers to their device memory and initializes their data.
 */
void Renderer::BindBuffersAndInitializeData(const std::span<OE::VK::BufferDataBindingInfo> bindingInfoList)
{
  using namespace OE::VK;
  static constexpr vk::BufferUsageFlags stageBufferUsage = {
    vk::BufferUsageFlagBits::eTransferSrc
  };
  static constexpr vk::MemoryPropertyFlags stageBufferMemProperties = {
    vk::MemoryPropertyFlagBits::eHostVisible |
    vk::MemoryPropertyFlagBits::eHostCoherent
  };

  // Create staging buffer
  vk::BufferCreateInfo bufferCreateInfo = {
    .size        = 1024,
    .usage       = stageBufferUsage,
    .sharingMode = vk::SharingMode::eExclusive
  };

  vk::raii::Buffer stagingBuffer(device, bufferCreateInfo);

  // Create Device Memory
  vk::MemoryRequirements memReq = stagingBuffer.getMemoryRequirements();

  uint32 memTypeIndex = FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, stageBufferMemProperties);

  vk::MemoryAllocateInfo allocateInfo = {
    .allocationSize  = memReq.size,
    .memoryTypeIndex = memTypeIndex
  };

  vk::raii::DeviceMemory stagingMemory(device, allocateInfo);

  // Bind staging buffer
  stagingBuffer.bindMemory(*stagingMemory, 0);

  // Map device memory
  void* mappedMemory = stagingMemory.mapMemory(0, memReq.size);

  // Create temporary command pool & command buffer for buffer transfer
  vk::CommandPoolCreateInfo poolInfo = {
    .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
    .queueFamilyIndex = renderQueueIndex
  };
  vk::raii::CommandPool         cmdPool   = vk::raii::CommandPool(device, poolInfo);
  vk::CommandBufferAllocateInfo allocInfo = {
    .commandPool        = cmdPool,
    .level              = vk::CommandBufferLevel::ePrimary,
    .commandBufferCount = 1
  };

  vk::raii::CommandBuffer cmdBuf = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

  cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });

  size_t srcCursor = 0;

  for (auto& bindInfo : bindingInfoList) {
    const BufferEntry& entry    = bufferEntriesPool[bindInfo.bufferHandle.index];
    const MemoryBlock& memBlock = memoryBlocksPool[entry.memoryHandle.index];

    // Bind entry and memory block
    entry.buffer.bindMemory(*memBlock.memory, entry.offset);

    // Not sure if alignement is required here.
    srcCursor = AlignOffset(srcCursor, entry.offset);

    // Update data for vertex data
    memcpy(static_cast<std::byte*>(mappedMemory) + srcCursor, bindInfo.pData, entry.size);

    // Record buffer copy command
    cmdBuf.copyBuffer(*stagingBuffer, *entry.buffer, vk::BufferCopy(srcCursor, 0, entry.size));

    // Move cursor.
    srcCursor += entry.size;
  } // for(auto& bindInfo : bindingInfoList)

  // End and submit command buffer.
  cmdBuf.end();
  renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
  renderQueue.waitIdle();
  stagingMemory.unmapMemory();
}