#pragma once

#include "Core/CoreMinimal.h"
#include "OpVkCommon/Minimal.h"
#include "OpVkCore/OpVkCore.h"
#include "OpVkCommon/Debug.h"
#include "OpVkTypes/Buffers.h"
#include "OpVkTypes/CommandContext.h"
#include "OpVkTypes/SwapChainContext.h"

// SDL
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

// STD
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <ranges>
#include <vector>
#include <optional>

class Renderer final
{
 public:  
  // SDL_Window pointer, only focusing on single window application so we make 
  // it a simple member variable.
  SDL_Window*                      pWindow = nullptr;

  // Global Vulkan Objects
  vk::raii::Context                context;
  vk::raii::Instance               instance         = nullptr;
  vk::raii::DebugUtilsMessengerEXT debugMessenger   = nullptr;
  vk::raii::SurfaceKHR             surface          = nullptr;
  vk::raii::PhysicalDevice         physicalDevice   = nullptr;
  vk::raii::Device                 device           = nullptr;
  vk::raii::Queue                  renderQueue      = nullptr;
  uint32                           renderQueueIndex = ~0;

  // Could decapsulate, but keeping it as its encapsulated objets
  // are tightly coupled. Could even add SurfaceKHR.
  Optim::SwapChainResource swapChain;

  vk::raii::DescriptorSetLayout        descriptorSetLayout = nullptr;
  vk::raii::PipelineLayout             pipelineLayout      = nullptr;
  vk::raii::DescriptorPool             descriptorPool      = nullptr;
  std::vector<vk::raii::DescriptorSet> descriptorSets;               

  vk::raii::Pipeline                   pipeline = nullptr;

  std::vector<Optim::FrameRenderer> frames;
  size_t                            frameIndex;
  bool                              frameBufferResized = false;

  // vk::raii::Buffer vertexBuffer = nullptr;                  // Vertex Buffer
  // vk::raii::Buffer indexBuffer  = nullptr;                  // Index Buffer

  std::vector<vk::raii::Buffer> uniformBuffers;             // Uniform Buffers, one per frame.
  std::vector<uint64>           uniformBuffersOffsets;      // Offsets for uniform buffers
  void*                         uniformBuffersMapped;       // Mapped memory pointers for uniform buffers.

  // vk::raii::DeviceMemory deviceMemory            = nullptr; // Device local memory
  vk::raii::DeviceMemory hostVisibleDeviceMemory = nullptr; // Host visible memory

  // TESTING

  OE::VK::BufferHandle vertexBufferHandle;
  OE::VK::BufferHandle indexBufferHandle;
  OE::VK::BufferHandle uniformBufferHandle;

  std::vector<OE::VK::MemoryBlock> memoryBlocksPool;
  std::vector<OE::VK::BufferEntry> bufferEntriesPool;
  
  /**
   * Initialized both Vertex and Index buffers.
   */
  void InitVertexAndIndexBuffers();

  /**
   * Initalizes the test uniform buffers as well as hostVisibleDeviceMemory variable.
   */
  void InitializeUniformBuffers();

  /**
   * Destroyes and creates a new swap chain. Currently called when the window
   * is being resized.
   */
  void RecreateSwapChain();

  /**
   * Updates the MVP UniformBuffer in the graphics pipeline. Currently makes
   * the displayed rectangle spin.
   */
  void UpdateUniformBuffer(int32 index, const vk::Extent2D& imageExtent);

  /**
   * Initialized both buffer entries.
   */
  inline void CreateBufferEntries()
  {
    std::vector<OE::VK::BufferCreateInfo> buffersCreateInfo;
    buffersCreateInfo.reserve(8);

    OE::VK::BufferCreateInfo vertexCreateInfo {
      .pBufferHandle = &vertexBufferHandle,
      .pData         = OE::VK::TEST::square_vertices.data(),
      .dataSize      = BinSize(OE::VK::TEST::square_vertices),
      .resourceType  = OE::VK::EBufferResourceType::Vertices
    };
    OE::VK::BufferCreateInfo indexCreateInfo {
      .pBufferHandle = &indexBufferHandle,
      .pData         = OE::VK::TEST::square_indices.data(),
      .dataSize      = BinSize(OE::VK::TEST::square_indices),
      .resourceType  = OE::VK::EBufferResourceType::Indices
    };

    buffersCreateInfo.push_back(std::move(vertexCreateInfo));
    buffersCreateInfo.push_back(std::move(indexCreateInfo));

    CreateBuffers(buffersCreateInfo);
  }

  inline void CreateBuffers(const std::span<OE::VK::BufferCreateInfo> createInfoList)
  {
    using namespace OE::VK;

    // Could create a stack vector using VK_MAX_MEMORY_TYPES macro as well for outer vector. 
    uint32_t memoryTypeCount = physicalDevice.getMemoryProperties().memoryTypeCount;
    std::vector<std::vector<BufferEntryCreationInfo>> allocationGroupes(memoryTypeCount);

    for(size_t i = 0; i < createInfoList.size(); i++) {
      // Get default usage flags for resource type.
      vk::BufferUsageFlags usageFlags = GetResourceUsageFlags(createInfoList[i].resourceType);

      vk::BufferCreateInfo bufferCreateInfo = {
        .size        = createInfoList[i].dataSize,
        .usage       = usageFlags,
        .sharingMode = vk::SharingMode::eExclusive
      };

      // Create buffer
      vk::raii::Buffer buffer(device, bufferCreateInfo);
      // Get memory requirements
      vk::MemoryRequirements memReq = buffer.getMemoryRequirements();
      // Get compatible memory type index.
      uint32 memoryTypeIndex = FindMemoryTypeIndex(physicalDevice, memReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);

      // Create a BufferEntry creation info into the corresponding memory type index
      allocationGroupes[memoryTypeIndex].push_back(BufferEntryCreationInfo{
        .buffer          = std::move(buffer),
        .usage           = usageFlags,
        .createInfoIndex = i });
    } // for(size_t i = 0; i < createInfoList.size(); i++) 


    std::vector<BufferDataBindingInfo> bufferBindingsInfo;
    bufferBindingsInfo.reserve(64);

    for (size_t i = 0; i < allocationGroupes.size(); i++) {
      // If a type has nothing to allocate skip.
      if(allocationGroupes[i].empty()) {
        continue;
      }

      /**
       * TODO:
       * For now we create a memory block even if another one with the memory type exists.
       * 
       * Eventually, add logic to check if an already compatible memory block 
       * exists and if there is enough space to add new objects. 
       */

      MemoryBlockHandle memoryHandle = { .index = memoryBlocksPool.size() };

      uint32_t                memoryTypeIndex = i;
      vk::DeviceSize          memoryBlockSize = 0;
      vk::DeviceSize          memoryCursor    = 0;
      vk::MemoryPropertyFlags propertyFlags   = physicalDevice.getMemoryProperties().memoryTypes[i].propertyFlags;

      // Start filling the memory 
      for (auto& info : allocationGroupes[i]) {
        vk::MemoryRequirements memReq = info.buffer.getMemoryRequirements();

        // Align memoryCursor
        memoryCursor = AlignOffset(memoryCursor, memReq.alignment);

        // Create entry
        BufferEntry entry = {
          .buffer       = std::move(info.buffer),
          .memoryHandle = memoryHandle,
          .offset       = memoryCursor,
          .size         = createInfoList[info.createInfoIndex].dataSize,
          .usage        = info.usage
        };

        Debug::PrintLn("New buffer created at offset {} of size {}", entry.offset, entry.size);

        // Move cursor of size bytes
        memoryCursor += memReq.size;

        // Create a buffer handle.
        BufferHandle nextHandle = {.index = bufferEntriesPool.size() };

        // Add buffer entry
        bufferEntriesPool.push_back(std::move(entry));

        // Set the handle for the higher level objects to use
        createInfoList[info.createInfoIndex].pBufferHandle->index = nextHandle.index;

        // Create buffer data binding structure.
        BufferDataBindingInfo bindInfo = {
          .bufferHandle = nextHandle,
          .pData        = createInfoList[info.createInfoIndex].pData
        };

        // Push the binding to list 
        bufferBindingsInfo.push_back(bindInfo);
      } // (auto& info : allocationGroupes[i]) 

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

      Debug::PrintLn("Creating DeviceMemory of index type {} block object of size: {}", memoryTypeIndex, memoryCursor);
    } // for (size_t i = 0; i < allocationGroupes.size(); i++)

    BindBuffers(bufferBindingsInfo);
    Debug::PrintLn("Buffer Created!");
  }

  void BindBuffers(const std::span<OE::VK::BufferDataBindingInfo> bindingInfoList)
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

    Debug::PrintLn("Staging buffer size: {}", memReq.size);

    // Map device memory
    void* mappedMemory = stagingMemory.mapMemory(0, memReq.size);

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

    for(auto& bindInfo : bindingInfoList) {
      const BufferEntry& entry    = bufferEntriesPool[bindInfo.bufferHandle.index];
      const MemoryBlock& memBlock = memoryBlocksPool[entry.memoryHandle.index];

      // Bind entry and memory block
      entry.buffer.bindMemory(*memBlock.memory, entry.offset);

      // Update data for vertex data
      memcpy(mappedMemory, bindInfo.pData, entry.size);

      Debug::PrintLn("Buffer entry size on staging: {}", entry.size);

      // Record commands and submit
      cmdBuf.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
      cmdBuf.copyBuffer(*stagingBuffer, *entry.buffer, vk::BufferCopy(0, 0, entry.size));
      cmdBuf.end();
      renderQueue.submit(vk::SubmitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cmdBuf }, nullptr);
      renderQueue.waitIdle();
    } // for(auto& bindInfo : bindingInfoList)

    stagingMemory.unmapMemory();
  }

  /**
   * Performs main initializations for Renderer members.
   */
  void Initialize(SDL_Window* pSDLWindow)
  {
    pWindow = pSDLWindow;

    // Create VkInstance object
    instance = Optim::CreateVkInstance(context);
    if (instance == nullptr) {
      throw std::runtime_error("VkInstance Initalization FAILURE");
    }

    // Create VkDebugUtilsMessengerEXT object if validation layers are enabled
    if constexpr (OE::VK::ENABLE_VALIDATION_LAYERS) {
      debugMessenger = OE::VK::DEBUG::CreateVkDebugUtilsMessengerEXT(instance);
      if (debugMessenger == nullptr) {
        throw std::runtime_error("VkDebugUtilsMessengerEXT Initalization FAILURE");
      }
    }

    // Create VKSurfaceKHR object
    surface = Optim::CreateVkSurfaceKHR(instance, pSDLWindow);
    if (surface == nullptr) {
      throw std::runtime_error("VkSurfaceKHR Initalization FAILURE");
    }

    // Select the most suitable physical device (GPU) for rendering
    physicalDevice = Optim::SelectVkPhysicalDevice(instance, surface);

    // Create logical device and render queue, with its index.
    auto [outDevice, outRenderQueue, outRenderQueueIndex] = Optim::CreateVkDeviceAndQueue(physicalDevice, surface);
    device           = std::move(outDevice);
    renderQueue      = std::move(outRenderQueue);
    renderQueueIndex = outRenderQueueIndex;

    // Create the initial SwapChainResources
    swapChain = Optim::SwapChainResource(device, physicalDevice, surface, pSDLWindow);
    if (!swapChain.IsValid()) {
      throw std::runtime_error("SwapChainResources Initalization FAILURE");
    }

    // Pipeline creation
    //  * Load Shader
    //  * Create `VkShaderModule`
    //  * Crate Shader Stages Info
    //  * Use Data to create a `VkPipeline` Object
    auto shadercode       = Optim::LoadCompiledShader("Shaders/uniformBuffers.spv");
    auto ShaderModule     = Optim::CreateVkShaderModule(shadercode, device);
    auto shaderStagesInfo = Optim::CreateVkPipelineShaderStageCreateInfoList(ShaderModule);

    descriptorSetLayout = Optim::CreateDescriptorSetLayout(device);
    pipelineLayout      = Optim::CreatePipelineLayout(device, descriptorSetLayout);
    
    pipeline = Optim::CreateVkPipeline(device, swapChain.ImageFormat().format, shaderStagesInfo, pipelineLayout);
    if (pipeline == nullptr) {
      throw std::runtime_error("VkPipeline Initalization FAILURE");
    }
    
    // Create FrameResources objects
    for (int32 i = 0; i < OE::VK::MAX_FRAMES_IN_FLIGHT; i++) {
      auto frame = Optim::FrameRenderer(device);
      frame.CmdResources() = Optim::CommandResources(device, renderQueueIndex);
      frames.emplace_back(std::move(frame));
    }

    InitializeUniformBuffers();

    // Create descriptor pool and populate sets.
    descriptorPool = Optim::CreateDescriptorPool(device);
    descriptorSets = Optim::CreateDescriptorSets(device, descriptorPool, descriptorSetLayout);

    for (int32 i = 0; i < OE::VK::MAX_FRAMES_IN_FLIGHT; i++) {
      vk::DescriptorBufferInfo bufferInfo = {
        .buffer = uniformBuffers[i],
        .offset = 0,
        .range  = sizeof(UniformBufferObject)
      };
      vk::WriteDescriptorSet descriptorWrite = {
        .dstSet          = descriptorSets[i],
        .dstBinding      = 0,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType  = vk::DescriptorType::eUniformBuffer,
        .pBufferInfo     = &bufferInfo
      };

      device.updateDescriptorSets(descriptorWrite, {});
    }

    // Vertex and Index buffers ressources allocation. 
    /*

    // Allocate Vertex buffer.
    vertexBuffer = OE::VK::CreateBuffer(
      device,
      BinSize(OE::VK::TEST::square_vertices),
      vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
      vk::SharingMode::eExclusive);

    // Allocate Index buffer
    indexBuffer = OE::VK::CreateBuffer(
      device,
      BinSize(OE::VK::TEST::square_indices),
      vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
      vk::SharingMode::eExclusive);

#ifndef NDEBUG
    assert(vertexBuffer != nullptr && "Failed to create 'vertexBuffer' object.");
    assert(indexBuffer != nullptr && "Failed to create 'indexBuffer' object.");
#endif

    // Get memory requirements for buffers.
    vk::MemoryRequirements  vertexMemReq = vertexBuffer.getMemoryRequirements();
    vk::MemoryRequirements  indexMemReq  = indexBuffer.getMemoryRequirements();

    uint32 vertexBufferMemIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, vertexMemReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);
    uint32 indexBufferMemIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, indexMemReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);

    uint64 vertexOffset = 0;
    uint64 indexOffset  = 0;

    // Vertex and index buffer alignement logic.
    uint64 totalSize = 0;
    // Add vertex buffer
    vertexOffset = OE::VK::AlignOffset(totalSize, vertexMemReq.alignment);
    totalSize    = vertexOffset + vertexMemReq.size;
    // Add index Buffer.
    indexOffset = OE::VK::AlignOffset(totalSize, indexMemReq.alignment);
    totalSize   = indexOffset + indexMemReq.size;

#ifndef NDEBUG
    assert(vertexBufferMemIndex == indexBufferMemIndex && "[VulkanRHI] Assertion Failure: Vertex and Index buffer do not share the same memory type index");
#endif
    deviceMemory = OE::VK::AllocateDeviceMemory(device, totalSize, vertexBufferMemIndex);

#ifndef NDEBUG
    assert(deviceMemory != nullptr && "[VulkanRHI] Assertion Failure: Failed to create vk device memory");
#endif

    // Bind buffers.
    vertexBuffer.bindMemory(*deviceMemory, vertexOffset);
    indexBuffer.bindMemory(*deviceMemory, indexOffset);

    InitVertexAndIndexBuffers();
    */

    CreateBufferEntries();
  }

  /**
   * Renders the scene.
   */
  void DrawFrame()
  {
    if (frameBufferResized) {
      frameBufferResized = false;
      RecreateSwapChain();
      return;
    }

    auto& currentFrame = frames[frameIndex];

    /**
     * Wait for frame slot to be signaled and free to be used. This fence gets
     * signaled when the last frame commands have finished being computed by
     * the GPU queue.
     */
    auto fenceResult = device.waitForFences(*currentFrame.InFlightFence(), vk::True, UINT64_MAX);
    if (fenceResult != vk::Result::eSuccess) {
      throw std::runtime_error("Failed to wait for inFlightFence");
    }

    /**
     * Aquire a new image index from the swap chain. Signal the presentCompleteSemaphore
     * of the active frame resource.
     */
    auto [result, imageIndex] = swapChain.SwapChain().acquireNextImage(UINT64_MAX, *currentFrame.PresentCompleteSemaphore(), nullptr);

    if (result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR || frameBufferResized) {
      frameBufferResized = false;
      RecreateSwapChain();
      return;
    }
    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
      assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
      throw std::runtime_error("Failed to acquire swap chain image");
    }

    device.resetFences(*currentFrame.InFlightFence());

    auto& commandBuffer = currentFrame.CmdResources().CmdBuffer();

    // Reset command buffer then start recodring commands for next frame.
    commandBuffer.reset();
    currentFrame.Start(swapChain.Images()[imageIndex], swapChain.ImageViews()[imageIndex], swapChain.ImageExtent());

    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline);
    
    commandBuffer.bindVertexBuffers(0, *bufferEntriesPool[vertexBufferHandle.index].buffer, {0});
    
    commandBuffer.bindIndexBuffer(*bufferEntriesPool[indexBufferHandle.index].buffer, 0, vk::IndexType::eUint32);
    
    commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 0, *descriptorSets[frameIndex], nullptr);
    
    commandBuffer.drawIndexed(static_cast<uint32>(OE::VK::TEST::square_indices.size()), 1, 0, 0, 0);

    currentFrame.End(swapChain.Images()[imageIndex]);

    // Only wait for the presentCompleteSemaphore during the color attachement
    // output stage.
    vk::PipelineStageFlags waitDstStageMask = vk::PipelineStageFlagBits::eColorAttachmentOutput;

    // Update uniform buffer before submitting work to gpu
    UpdateUniformBuffer(frameIndex, swapChain.ImageExtent());

    /**
     * Commands submit:
     * When submitting wait for the last inf lsight frame to have finished
     * presenting before starting to record into the swap chain image.
     *
     * When the queue finishes, signal for the rendering finished semaphore
     * of the acquired image in the swap chain, not on the frame in flight.
     *
     * Additionaly, signal for the frame's in flight fence, so that the next
     * CPU cycle can already start recording the next frame's command without
     * waiting for the presentation to be finished, as the current frame
     * already waits for the last one's present operation to be completed when
     * submitting commands one the GPU queue.
     */
    const vk::SubmitInfo submitInfo = {
      .waitSemaphoreCount   = 1,
      .pWaitSemaphores      = &(*currentFrame.PresentCompleteSemaphore()),
      .pWaitDstStageMask    = &waitDstStageMask,
      .commandBufferCount   = 1,
      .pCommandBuffers      = &(*commandBuffer),
      .signalSemaphoreCount = 1,
      .pSignalSemaphores    = &(*swapChain.RenderFinishedSemaphore()[imageIndex])
    };
    
    renderQueue.submit(submitInfo, *currentFrame.InFlightFence());

    /**
     * Presentation:
     *
     * Tell queue to present the buffer content of the acquired image index in
     * this frame.
     *
     * And wait for the swap chain image's render finished semaphore's to be
     * signaled before starting presentation operations.
     */
    const vk::PresentInfoKHR presentInfo = {
      .waitSemaphoreCount = 1,
      .pWaitSemaphores    = &(*swapChain.RenderFinishedSemaphore()[imageIndex]),
      .swapchainCount     = 1,
      .pSwapchains        = &(*swapChain.SwapChain()),
      .pImageIndices      = &imageIndex
    };

    result = renderQueue.presentKHR(presentInfo);

    if (result == vk::Result::eSuboptimalKHR || result == vk::Result::eErrorOutOfDateKHR || frameBufferResized) {
      frameBufferResized = false;
      RecreateSwapChain();
    }
    
    // Advance frame index
    frameIndex = (frameIndex + 1) % OE::VK::MAX_FRAMES_IN_FLIGHT;
  }
};