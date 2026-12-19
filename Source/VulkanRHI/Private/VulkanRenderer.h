#pragma once

#include "Core/CoreMinimal.h"
#include "OpVkCommon/Minimal.h"
#include "OpVkCore/OpVkCore.h"
#include "OpVkDebug/Debug.h"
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

class Renderer final
{
 public:
  static constexpr inline int32 MAX_FRAMES_IN_FLIGHT = 2;
  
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

  vk::raii::DescriptorSetLayout        descriptorSetLayout = nullptr; // NEW
  vk::raii::PipelineLayout             pipelineLayout      = nullptr; // NEW
  vk::raii::DescriptorPool             descriptorPool      = nullptr; // NEW
  std::vector<vk::raii::DescriptorSet> descriptorSets;                // NEW

  vk::raii::Pipeline                   pipeline = nullptr;

  
  std::vector<Optim::FrameRenderer> frames;
  size_t                            frameIndex;
  bool                              frameBufferResized = false;
  
  // Testing for vertex and index buffer creation.
  vk::raii::DeviceMemory deviceMemory  = nullptr;
  vk::raii::Buffer       vertexBuffer2 = nullptr;
  vk::raii::Buffer       indexBuffer2  = nullptr;
  std::vector<GpuBuffer> uniformBuffers;  // List of uniform buffers, one per frame in flight

  // BufferData _test_vertexBuffer;
  // TEST FIELD
  std::vector<Vertex> testVertices = {
    { { -0.5f, -0.5f }, { 1.0f, 0.0f, 0.0f } },
    {  { 0.5f, -0.5f }, { 0.0f, 1.0f, 0.0f } },
    {   { 0.5f, 0.5f }, { 0.0f, 0.0f, 1.0f } },
    {  { -0.5f, 0.5f }, { 1.0f, 1.0f, 1.0f } }
  };
  std::vector<uint32> indices = {
    0, 1, 2, 2, 3, 0
  };

  /**
   * Initalizes the test vertex buffer using a staging buffer.
   */
  // void InitalizeVertexBuffer();

  /**
   * Initalizes the test vertex buffer using a staging buffer.
   */
  // void InitializeIndexBuffer();

  /**
   * Initalizes the test vertex buffer using a staging buffer.
   */
  void InitalizeVertexBuffer2();

  /**
   * Initalizes the test vertex buffer using a staging buffer.
   */
  void InitializeIndexBuffer2();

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
    if constexpr (Optim::VK::enableValidationLayers) {
      debugMessenger = Optim::VK::Debug::CreateVkDebugUtilsMessengerEXT(instance);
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
    for (int32 i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      auto frame = Optim::FrameRenderer(device);
      frame.CmdResources() = Optim::CommandResources(device, renderQueueIndex);
      frames.emplace_back(std::move(frame));
    }

    // Create Uniform buffers
    for (int32 i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      GpuBuffer tempUniformBuffer(
        device,
        physicalDevice,
        sizeof(UniformBufferObject),
        vk::BufferUsageFlagBits::eUniformBuffer,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
        // Cache mapped memory in pointer. Less expensive than per frame mapping.
        tempUniformBuffer.pMappedMemory = tempUniformBuffer.deviceMemory.mapMemory(0, sizeof(UniformBufferObject));
        uniformBuffers.emplace_back(std::move(tempUniformBuffer));
    }

    // Create descriptor pool and populate sets.
    descriptorPool = Optim::CreateDescriptorPool(device);
    descriptorSets = Optim::CreateDescriptorSets(device, descriptorPool, descriptorSetLayout);

    for (int32 i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vk::DescriptorBufferInfo bufferInfo = {
        .buffer = uniformBuffers[i].buffer,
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
    
    /**
     * TESTING
     * 
     * The code below serves as testing a more procedural and efficient memory 
     * allocation logic than what is currently used.
     * 
     * All objects are local to the current function and will be destroyes once
     * function ends.
     */

    // Allocate Vertex buffer.
    vertexBuffer2 = OE::VK::CreateBuffer(
      device,
      BinSize(testVertices),
      vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
      vk::SharingMode::eExclusive);

    // Allocate Index buffer
    indexBuffer2 = OE::VK::CreateBuffer(
      device,
      BinSize(indices),
      vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
      vk::SharingMode::eExclusive);

#ifndef NDEBUG
    assert(vertexBuffer2 != nullptr && "Failed to create 'vertexBuffer2' object.");
    assert(indexBuffer2 != nullptr && "Failed to create 'indexBuffer2' object.");
#endif

    // Get memory requirements for buffers.
    vk::MemoryRequirements  vertexMemReq = vertexBuffer2.getMemoryRequirements();
    vk::MemoryRequirements  indexMemReq  = indexBuffer2.getMemoryRequirements();
    
    // Info for vertex buffer
    Debug::PrintLn("Vertex Buffer Memory requirements info:");
    Debug::PrintLn("  Size:             {}", vertexMemReq.size);
    Debug::PrintLn("  Alignement:       {}", vertexMemReq.alignment);
    Debug::PrintLn("  Memory Type Bits: {}", vertexMemReq.memoryTypeBits);
    // Info for index buffer
    Debug::PrintLn("Index Buffer Memory requirements info:");
    Debug::PrintLn("  Size:             {}", indexMemReq.size);
    Debug::PrintLn("  Alignement:       {}", indexMemReq.alignment);
    Debug::PrintLn("  Memory Type Bits: {}", indexMemReq.memoryTypeBits);

    uint32 vertexBufferMemIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, vertexMemReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);
    uint32 indexBufferMemIndex = OE::VK::FindMemoryTypeIndex(physicalDevice, indexMemReq.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);

    Debug::PrintLn("Best Index for Vertex buffer {}", vertexBufferMemIndex);
    Debug::PrintLn("Best Index for Index buffer {}", indexBufferMemIndex);

    uint64 vertexOffset = 0;
    uint64 indexOffset  = 0;

    // Vertex and index buffer alignement logic.
    uint64 totalSize = 0;
    // Add VertexBuffer
    vertexOffset = OE::VK::AlignOffset(totalSize, vertexMemReq.alignment);
    totalSize    = vertexOffset + vertexMemReq.size;
    // Add index Buffer.
    indexOffset = OE::VK::AlignOffset(totalSize, indexMemReq.alignment);
    totalSize   = indexOffset + indexMemReq.size;

    // Debug debug print.
    Debug::PrintLn("VertexBuffer offset: {}, Index Buffer offset: {}, Total Size: {}", vertexOffset, indexOffset, totalSize);

#ifndef NDEBUG
    assert(vertexBufferMemIndex == indexBufferMemIndex && "[VulkanRHI] Assertion Failure: Vertex and Index buffer do not share the same memory type index");
#endif
    deviceMemory = OE::VK::AllocateDeviceMemory(device, totalSize, vertexBufferMemIndex);

#ifndef NDEBUG
    assert(deviceMemory != nullptr && "[VulkanRHI] Assertion Failure: Failed to create vk device memory");
#endif
    // Bind buffers.
    vertexBuffer2.bindMemory(*deviceMemory, vertexOffset);
    indexBuffer2.bindMemory(*deviceMemory, indexOffset);

    Debug::PrintLn("Buffers bound to device memory.");

    InitalizeVertexBuffer2(); 
    InitializeIndexBuffer2();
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
    
    commandBuffer.bindVertexBuffers(0, *vertexBuffer2, {0});
    
    commandBuffer.bindIndexBuffer(*indexBuffer2, 0, vk::IndexType::eUint32);
    
    commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 0, *descriptorSets[frameIndex], nullptr);
    
    commandBuffer.drawIndexed(static_cast<uint32>(indices.size()), 1, 0, 0, 0);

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
    frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
  }
};