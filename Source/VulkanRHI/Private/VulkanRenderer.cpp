/**
 * TODO:
 * -  Check if swap chain recreation could be optimized by not having to destroy
 *    all older objects everytime the windows is resized.
 */

#include "VulkanRenderer.h"

/**
 * Initalizes the test vertex buffer using a staging buffer.
 */
// void Renderer::InitalizeVertexBuffer()
// {
//   // static constexpr vk::BufferUsageFlags stageBufferUsage{
//   //   vk::BufferUsageFlagBits::eTransferSrc
//   // };
//   // static constexpr vk::MemoryPropertyFlags stageBufferMemoryProperties{
//   //   vk::MemoryPropertyFlagBits::eHostVisible |
//   //   vk::MemoryPropertyFlagBits::eHostCoherent
//   // };

//   // GpuBuffer stagingBuffer(
//   //   device,
//   //   physicalDevice,
//   //   BinSize(testVertices),
//   //   stageBufferUsage,
//   //   stageBufferMemoryProperties);

//   // stagingBuffer.Map(testVertices.data(), BinSize(testVertices));

//   // // Create temporary command pool & command buffer for buffer transfer
//   // vk::CommandPoolCreateInfo poolInfo{
//   //   .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
//   //   .queueFamilyIndex = renderQueueIndex
//   // };

//   // vk::raii::CommandPool cmdPool = vk::raii::CommandPool(device, poolInfo);

//   // vk::CommandBufferAllocateInfo allocInfo{
//   //   .commandPool        = cmdPool,
//   //   .level              = vk::CommandBufferLevel::ePrimary,
//   //   .commandBufferCount = 1
//   // };

//   // vk::raii::CommandBuffer cmdBuf = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

//   // // Record command to copy from staging buffer to vertex buffer
//   // cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
//   // cmdBuf.copyBuffer(*stagingBuffer.Buffer(), *vertexBuffer.Buffer(), vk::BufferCopy(0, 0, BinSize(testVertices)));
//   // cmdBuf.end();

//   // // Submit work to queue then, simply wait for it to be idle. (Could use a fence as well)
//   // renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);

//   // renderQueue.waitIdle();
// }

// /**
//  * Initalizes the test index buffer using a staging buffer.
//  */
// void Renderer::InitializeIndexBuffer()
// {
//   // static constexpr vk::BufferUsageFlags stageBufferUsage{
//   //   vk::BufferUsageFlagBits::eTransferSrc
//   // };
//   // static constexpr vk::MemoryPropertyFlags stageBufferMemoryProperties{
//   //   vk::MemoryPropertyFlagBits::eHostVisible |
//   //   vk::MemoryPropertyFlagBits::eHostCoherent
//   // };

//   // GpuBuffer stagingBuffer(
//   //   device,
//   //   physicalDevice,
//   //   BinSize(testVertices),
//   //   stageBufferUsage,
//   //   stageBufferMemoryProperties);

//   // // Map index buffer data
//   // stagingBuffer.Map(indices.data(), BinSize(indices));

//   // // Create temporary command pool & command buffer for buffer transfer
//   // vk::CommandPoolCreateInfo poolInfo{
//   //   .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
//   //   .queueFamilyIndex = renderQueueIndex
//   // };

//   // auto cmdPool = vk::raii::CommandPool(device, poolInfo);

//   // vk::CommandBufferAllocateInfo allocInfo{
//   //   .commandPool        = cmdPool,
//   //   .level              = vk::CommandBufferLevel::ePrimary,
//   //   .commandBufferCount = 1
//   // };

//   // auto cmdBuf = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

//   // // Record command to copy from staging buffer to vertex buffer
//   // cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
//   // cmdBuf.copyBuffer(*stagingBuffer.Buffer(), *indexBuffer.Buffer(), vk::BufferCopy(0, 0, BinSize(indices)));
//   // cmdBuf.end();

//   // // Submit work to queue then, simply wait for it to be idle. (Could use a fence as well)
//   // renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
//   // renderQueue.waitIdle();
// }

/**
 * New version of InitializeVertexBuffer function.
 */
void Renderer::InitalizeVertexBuffer2()
{
  static constexpr vk::BufferUsageFlags stageBufferUsage = {
    vk::BufferUsageFlagBits::eTransferSrc
  };
  static constexpr vk::MemoryPropertyFlags stageBufferMemProperties = {
    vk::MemoryPropertyFlagBits::eHostVisible |
    vk::MemoryPropertyFlagBits::eHostCoherent
  };

  // Create VkBuffer object.
  vk::raii::Buffer stagingBuffer = OE::VK::CreateBuffer(device, BinSize(testVertices), stageBufferUsage, vk::SharingMode::eExclusive);

  vk::MemoryRequirements memReq = stagingBuffer.getMemoryRequirements();

  // Get required memory index.
  uint32 memIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, stageBufferMemProperties);

  // Allocate device memory and bind buffer to it.
  vk::raii::DeviceMemory stagingDeviceMemory = OE::VK::AllocateDeviceMemory(device, memReq.size, memIndex);
  stagingBuffer.bindMemory(*stagingDeviceMemory, 0);

  // Map device memory, copy vertex data to memory, then unmap memory.
  void* mappedMemory = stagingDeviceMemory.mapMemory(0, BinSize(testVertices));
  memcpy(mappedMemory, testVertices.data(), BinSize(testVertices));
  stagingDeviceMemory.unmapMemory();

  // Create temporary command pool & command buffer for buffer transfer
  vk::CommandPoolCreateInfo poolInfo{
    .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
    .queueFamilyIndex = renderQueueIndex
  };

  vk::raii::CommandPool cmdPool = vk::raii::CommandPool(device, poolInfo);

  vk::CommandBufferAllocateInfo allocInfo{
    .commandPool        = cmdPool,
    .level              = vk::CommandBufferLevel::ePrimary,
    .commandBufferCount = 1
  };

  vk::raii::CommandBuffer cmdBuf = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

  // Start recording commands to copy vertex data from staging memory
  // to device local memory buffers.
  cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
  cmdBuf.copyBuffer(*stagingBuffer, *vertexBuffer2, vk::BufferCopy(0, 0, BinSize(testVertices)));
  cmdBuf.end();

  // Submit work to queue then, simply wait for it to be idle. (Could use a fence as well)
  renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
  renderQueue.waitIdle();
}

/**
 * New version of InitializeIndexBuffer function.
 */
void Renderer::InitializeIndexBuffer2()
{
  static constexpr vk::BufferUsageFlags stageBufferUsage = {
    vk::BufferUsageFlagBits::eTransferSrc
  };
  static constexpr vk::MemoryPropertyFlags stageBufferMemProperties = {
    vk::MemoryPropertyFlagBits::eHostVisible |
    vk::MemoryPropertyFlagBits::eHostCoherent
  };

  // Create VkBuffer object.
  vk::raii::Buffer stagingBuffer = OE::VK::CreateBuffer(device, BinSize(indices), stageBufferUsage, vk::SharingMode::eExclusive);

  vk::MemoryRequirements memReq = stagingBuffer.getMemoryRequirements();

  // Get required memory index.
  uint32 memIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, stageBufferMemProperties);

  // Allocate device memory and bind buffer to it.
  vk::raii::DeviceMemory stagingDeviceMemory = OE::VK::AllocateDeviceMemory(device, memReq.size, memIndex);
  stagingBuffer.bindMemory(*stagingDeviceMemory, 0);

  // Map device memory, copy vertex data to memory, then unmap memory.
  void* mappedMemory = stagingDeviceMemory.mapMemory(0, BinSize(indices));
  memcpy(mappedMemory, indices.data(), BinSize(indices));
  stagingDeviceMemory.unmapMemory();

  // Create temporary command pool & command buffer for buffer transfer
  vk::CommandPoolCreateInfo poolInfo{
    .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
    .queueFamilyIndex = renderQueueIndex
  };

  vk::raii::CommandPool cmdPool = vk::raii::CommandPool(device, poolInfo);

  vk::CommandBufferAllocateInfo allocInfo{
    .commandPool        = cmdPool,
    .level              = vk::CommandBufferLevel::ePrimary,
    .commandBufferCount = 1
  };

  vk::raii::CommandBuffer cmdBuf = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

  // Start recording commands to copy vertex data from staging memory
  // to device local memory buffers.
  cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
  cmdBuf.copyBuffer(*stagingBuffer, *indexBuffer2, vk::BufferCopy(0, 0, BinSize(indices)));
  cmdBuf.end();

  // Submit work to queue then, simply wait for it to be idle. (Could use a fence as well)
  renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
  renderQueue.waitIdle();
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

  // cBuffer.model = glm::transpose(cBuffer.model);
  // cBuffer.view  = glm::transpose(cBuffer.view);
  // cBuffer.proj  = glm::transpose(cBuffer.proj);

  memcpy(uniformBuffers[index].pMappedMemory, &cBuffer, sizeof(cBuffer));
};