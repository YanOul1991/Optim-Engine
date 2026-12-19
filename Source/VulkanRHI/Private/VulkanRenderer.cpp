/**
 * TODO:
 * -  Check if swap chain recreation could be optimized by not having to destroy
 *    all older objects everytime the windows is resized.
 */

#include "VulkanRenderer.h"

/**
 * New version of InitializeVertexBuffer function.
 void Renderer::InitalizeVertexBuffer()
 {
   static constexpr vk::BufferUsageFlags stageBufferUsage = {
     vk::BufferUsageFlagBits::eTransferSrc
   };
   static constexpr vk::MemoryPropertyFlags stageBufferMemProperties = {
     vk::MemoryPropertyFlagBits::eHostVisible |
     vk::MemoryPropertyFlagBits::eHostCoherent
   };
 
   // Create VkBuffer object.
   vk::raii::Buffer stagingBuffer = OE::VK::CreateBuffer(device, BinSize(OE::VK::TEST::square_vertices), stageBufferUsage, vk::SharingMode::eExclusive);
 
   vk::MemoryRequirements memReq = stagingBuffer.getMemoryRequirements();
 
   // Get required memory index.
   uint32 memIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, stageBufferMemProperties);
 
   // Allocate device memory and bind buffer to it.
   vk::raii::DeviceMemory stagingDeviceMemory = OE::VK::AllocateDeviceMemory(device, memReq.size, memIndex);
   stagingBuffer.bindMemory(*stagingDeviceMemory, 0);
 
   // Map device memory, copy vertex data to memory, then unmap memory.
   void* mappedMemory = stagingDeviceMemory.mapMemory(0, BinSize(OE::VK::TEST::square_vertices));
   memcpy(mappedMemory, OE::VK::TEST::square_vertices.data(), BinSize(OE::VK::TEST::square_vertices));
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
   cmdBuf.copyBuffer(*stagingBuffer, *vertexBuffer, vk::BufferCopy(0, 0, BinSize(OE::VK::TEST::square_vertices)));
   cmdBuf.end();
 
   // Submit work to queue then, simply wait for it to be idle. (Could use a fence as well)
   renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
   renderQueue.waitIdle();
 }
 */

/**
 * New version of InitializeIndexBuffer function.
 void Renderer::InitializeIndexBuffer()
 {
   static constexpr vk::BufferUsageFlags stageBufferUsage = {
     vk::BufferUsageFlagBits::eTransferSrc
   };
   static constexpr vk::MemoryPropertyFlags stageBufferMemProperties = {
     vk::MemoryPropertyFlagBits::eHostVisible |
     vk::MemoryPropertyFlagBits::eHostCoherent
   };
 
   // Create VkBuffer object.
   vk::raii::Buffer stagingBuffer = OE::VK::CreateBuffer(device, BinSize(OE::VK::TEST::square_indices), stageBufferUsage, vk::SharingMode::eExclusive);
 
   vk::MemoryRequirements memReq = stagingBuffer.getMemoryRequirements();
 
   // Get required memory index.
   uint32 memIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, stageBufferMemProperties);
 
   // Allocate device memory and bind buffer to it.
   vk::raii::DeviceMemory stagingDeviceMemory = OE::VK::AllocateDeviceMemory(device, memReq.size, memIndex);
   stagingBuffer.bindMemory(*stagingDeviceMemory, 0);
 
   // Map device memory, copy vertex data to memory, then unmap memory.
   void* mappedMemory = stagingDeviceMemory.mapMemory(0, BinSize(OE::VK::TEST::square_indices));
   memcpy(mappedMemory, OE::VK::TEST::square_indices.data(), BinSize(OE::VK::TEST::square_indices));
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
   cmdBuf.copyBuffer(*stagingBuffer, *indexBuffer, vk::BufferCopy(0, 0, BinSize(OE::VK::TEST::square_indices)));
   cmdBuf.end();
 
   // Submit work to queue then, simply wait for it to be idle. (Could use a fence as well)
   renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
   renderQueue.waitIdle();
 }
 */

void Renderer::InitVertexAndIndexBuffers()
{
  static constexpr vk::BufferUsageFlags stageBufferUsage = {
    vk::BufferUsageFlagBits::eTransferSrc
  };
  static constexpr vk::MemoryPropertyFlags stageBufferMemProperties = {
    vk::MemoryPropertyFlagBits::eHostVisible |
    vk::MemoryPropertyFlagBits::eHostCoherent
  };

  uint64 bufferSize = std::max(BinSize(OE::VK::TEST::square_vertices), BinSize(OE::VK::TEST::square_indices));

  // Create VkBuffer object and get its requirements.
  vk::raii::Buffer       stagingBuffer = OE::VK::CreateBuffer(device, bufferSize, stageBufferUsage, vk::SharingMode::eExclusive);
  vk::MemoryRequirements memReq        = stagingBuffer.getMemoryRequirements();

  // Get required memory index.
  uint32 memIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, stageBufferMemProperties);

  // Allocate device memory and bind staging buffer.
  vk::raii::DeviceMemory stagingDeviceMemory = OE::VK::AllocateDeviceMemory(device, memReq.size, memIndex);
  stagingBuffer.bindMemory(*stagingDeviceMemory, 0);

  // Map device memory
  void* mappedMemory = stagingDeviceMemory.mapMemory(0, BinSize(OE::VK::TEST::square_vertices));

  // Create temporary command pool & command buffer for buffer transfer
  vk::CommandPoolCreateInfo poolInfo = {
    .flags            = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
    .queueFamilyIndex = renderQueueIndex
  };

  vk::raii::CommandPool cmdPool = vk::raii::CommandPool(device, poolInfo);

  vk::CommandBufferAllocateInfo allocInfo = {
    .commandPool        = cmdPool,
    .level              = vk::CommandBufferLevel::ePrimary,
    .commandBufferCount = 1
  };

  vk::raii::CommandBuffer cmdBuf = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

  // Update data for vertex data
  memcpy(mappedMemory, OE::VK::TEST::square_vertices.data(), BinSize(OE::VK::TEST::square_vertices));

  // Record commands and submit
  cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
  cmdBuf.copyBuffer(*stagingBuffer, *vertexBuffer, vk::BufferCopy(0, 0, BinSize(OE::VK::TEST::square_vertices)));
  cmdBuf.end();
  renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
  renderQueue.waitIdle();

  // Update for index data
  memcpy(mappedMemory, OE::VK::TEST::square_indices.data(), BinSize(OE::VK::TEST::square_indices));

  // Record commands and submit.
  cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
  cmdBuf.copyBuffer(*stagingBuffer, *indexBuffer, vk::BufferCopy(0, 0, BinSize(OE::VK::TEST::square_indices)));
  cmdBuf.end();
  renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
  renderQueue.waitIdle();

  // Unmap memory
  stagingDeviceMemory.unmapMemory();

  Debug::PrintLn("Initialized vertex and index buffers with single staging resources allocation.");
}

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

  // cBuffer.model = glm::transpose(cBuffer.model);
  // cBuffer.view  = glm::transpose(cBuffer.view);
  // cBuffer.proj  = glm::transpose(cBuffer.proj);

  void* dst = static_cast<std::byte*>(uniformBuffersMapped) + uniformBuffersOffsets[index];

  memcpy(dst, &cBuffer, sizeof(cBuffer));
};