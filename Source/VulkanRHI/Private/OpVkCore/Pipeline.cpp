#include "OpVkCore/Pipeline.h"

#include <filesystem>
#include <fstream>

std::vector<char> Optim::LoadCompiledShader(const char* filename)
{
  // std::ios::ate    -> Start reading at the end of file.
  // std::ios::binary -> Read file as binary format
  std::ifstream file(filename, std::ios::ate | std::ios::binary);

  if (!file.is_open()) {
    throw std::runtime_error("Failed to open shader file.");
  }
  
  std::vector<char> buffer(file.tellg());
  file.seekg(0, std::ios::beg);
  file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
  file.close();

  return buffer;
}

vk::raii::ShaderModule Optim::CreateVkShaderModule(const std::vector<char>& bytecode, const vk::raii::Device& device)
{
  vk::ShaderModuleCreateInfo createInfo{
    .codeSize = bytecode.size() * sizeof(char),
    .pCode    = reinterpret_cast<const uint32*>(bytecode.data())
  };
  return vk::raii::ShaderModule(device, createInfo);
}

// The shader stages entrypoints names are fixed and program
// looks for those specefic ones:
//  Vertex Shader         -> VertexMain
//  Fragment/Pixel Shader -> FragmentMain
//
std::vector<vk::PipelineShaderStageCreateInfo> Optim::CreateVkPipelineShaderStageCreateInfoList(const vk::raii::ShaderModule& shaderModule)
{
  vk::PipelineShaderStageCreateInfo vertexShaderStageInfo{
    .stage  = vk::ShaderStageFlagBits::eVertex,
    .module = shaderModule,
    .pName  = "VertexMain"
  };

  vk::PipelineShaderStageCreateInfo fragmentShaderStageInfo{
    .stage  = vk::ShaderStageFlagBits::eFragment,
    .module = shaderModule,
    .pName  = "FragmentMain"
  };

  return {
    vertexShaderStageInfo,
    fragmentShaderStageInfo
  };
}

vk::raii::Pipeline Optim::CreateVkPipeline(
  const vk::raii::Device&                               device,
  const vk::Format&                                     colorAttachmentFormat,
  const std::vector<vk::PipelineShaderStageCreateInfo>& stagesInfo,
  const vk::raii::PipelineLayout&                       pipelineLayout)
{
#ifndef NDEBUG
  // Assert parameters validity
  assert(device         != nullptr && "[VulkanRHI] assertion failed: [Optim::CreateVkPipeline] argument 'device' is null.");
  assert(pipelineLayout != nullptr && "[VulkanRHI] assertion failed: [Optim::CreateVkPipeline] argument 'pipelineLayout' is null.");
#endif

  // Dynamic States allows to change pipeline configurations when we record
  // commands.
  //
  // For example, settings the viewport and scissors as dyanmic state, allows
  // to call some specefic functions such as `vkCmdSetViewport` or
  // `vkCmdSetScissor` after calling `CommandBuffer::begin`.
  //
  // It will allow to update those without having to recreate the whole pipeline,
  // when the render surface's size does change.
  std::vector<vk::DynamicState> dynamicStates = {
    vk::DynamicState::eViewport,
    vk::DynamicState::eScissor
  };
  vk::PipelineDynamicStateCreateInfo dynamicState{
    .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
    .pDynamicStates    = dynamicStates.data()
  };

  /**
   * VERTEX INPUT
   *
   * REFERENCE: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineVertexInputStateCreateInfo.html
   *
   * For now used as is.
   */

  auto bindingDesc   = Vertex::GetBindingDescription();
  auto attributeDesc = Vertex::GetAttributeDescription();

  vk::PipelineVertexInputStateCreateInfo vertexInputInfo{
    .vertexBindingDescriptionCount   = 1,
    .pVertexBindingDescriptions      = &bindingDesc,
    .vertexAttributeDescriptionCount = static_cast<uint32>(attributeDesc.size()),
    .pVertexAttributeDescriptions    = attributeDesc.data()
  };

  /**
   * INPUT ASSEMBLY
   *
   * REFERENCE: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineInputAssemblyStateCreateInfo.html
   */
  vk::PipelineInputAssemblyStateCreateInfo inputAssemblyInfo{
    .topology = vk::PrimitiveTopology::eTriangleList,
  };

  /**
   * VEIEWPORTS & SCISSORS
   *
   * REFERENCE: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineViewportStateCreateInfo.html
   *
   * Because we are using dynamic states, we dont need to use  `pViewports` and
   * `pScissors` to the `PipelineViewportStateCreateInfo` struct, as it will
   * be ignored by Vulkan anyway.
   *
   * Commented the viewport and scissor structs, they can be ignored, because
   * of dyanmic state use.
   */
  // vk::Viewport viewport{ 0.0f, 0.0f, static_cast<float>(swapChainCtx.swapChainExtent.width), static_cast<float>(swapChainCtx.swapChainExtent.height), 0.0f, 1.0f };
  // vk::Rect2D   scissor {
  //   vk::Offset2D{ 0, 0 },
  //   swapChainCtx.swapChainExtent
  // };
  vk::PipelineViewportStateCreateInfo viewportState{
    .viewportCount = 1,
    .scissorCount  = 1
  };

  /**
   * RASTERIZER
   *
   * REFERENCE: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineRasterizationStateCreateInfo.html
   */
  vk::PipelineRasterizationStateCreateInfo rasterizer{
    .depthClampEnable        = vk::False,
    .rasterizerDiscardEnable = vk::False,
    .polygonMode             = vk::PolygonMode::eFill,
    .cullMode                = vk::CullModeFlagBits::eBack,
    .frontFace               = vk::FrontFace::eCounterClockwise,
    .depthBiasEnable         = vk::False,
    .depthBiasConstantFactor = 0.0f,  
    .depthBiasClamp          = 0.0f,
    .depthBiasSlopeFactor    = 0.0f,
    .lineWidth               = 1.0f
  };

  /**
   * MULTISAMPLING
   *
   * REFRRENCE: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineMultisampleStateCreateInfo.html
   */
  vk::PipelineMultisampleStateCreateInfo multisampling{
    .rasterizationSamples = vk::SampleCountFlagBits::e1,
    .sampleShadingEnable  = vk::False
  };

  /**
   * DEPTH & STENCIL TESTING
   *
   * REFERENCE: https://registry.khronos.org/vulkan/specs/latest/man/html/VkPipelineDepthStencilStateCreateInfo.html
   *
   * @todo
   * Come back to this eventually
   */
  vk::PipelineDepthStencilStateCreateInfo depthStencil;

  /**
   * COLOR BLENDING
   *
   * REFERENCE: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineColorBlendAttachmentState.html
   *
   */
  vk::PipelineColorBlendAttachmentState colorBlendAttachement{
    .blendEnable         = vk::True,
    .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
    .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
    .colorBlendOp        = vk::BlendOp::eAdd,
    .srcAlphaBlendFactor = vk::BlendFactor::eOne,
    .dstAlphaBlendFactor = vk::BlendFactor::eZero,
    .colorWriteMask      = vk::ColorComponentFlagBits::eR |
                           vk::ColorComponentFlagBits::eG |
                           vk::ColorComponentFlagBits::eB |
                           vk::ColorComponentFlagBits::eA
  };

  vk::PipelineColorBlendStateCreateInfo colorBlending{
    .logicOpEnable   = vk::False,
    .logicOp         = vk::LogicOp::eCopy,
    .attachmentCount = 1,
    .pAttachments    = &colorBlendAttachement
  };

  // PIPELINE LAYOUT
  // vk::raii::PipelineLayout     pipelineLayout     = nullptr;
  // vk::PipelineLayoutCreateInfo pipelineLayoutInfo = {
  //   .setLayoutCount         = 1,
  //   .pSetLayouts            = &*descriptorSetLayout,
  //   .pushConstantRangeCount = 0
  // };

  // vk::raii::PipelineLayout pipelineLayout = vk::raii::PipelineLayout(device, pipelineLayoutInfo);

  // GraphicsPipelineCreateInfo
  vk::GraphicsPipelineCreateInfo graphicsPipelineCreateInfo = {
    .stageCount          = static_cast<uint32_t>(stagesInfo.size()),
    .pStages             = stagesInfo.data(),
    .pVertexInputState   = &vertexInputInfo,
    .pInputAssemblyState = &inputAssemblyInfo,
    .pViewportState      = &viewportState,
    .pRasterizationState = &rasterizer,
    .pMultisampleState   = &multisampling,
    .pColorBlendState    = &colorBlending,
    .pDynamicState       = &dynamicState,
    .layout              = pipelineLayout,
    .renderPass          = nullptr
  };

  // Pipeline rendering create info
  vk::PipelineRenderingCreateInfo pipelineRenderingCreateInfo = {
    .colorAttachmentCount    = 1,
    .pColorAttachmentFormats = &colorAttachmentFormat
  };

  vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
    graphicsPipelineCreateInfo,
    pipelineRenderingCreateInfo
  };

  return vk::raii::Pipeline(device, nullptr, pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());
}

/**
 * 
 */
vk::raii::DescriptorSetLayout Optim::CreateDescriptorSetLayout(const vk::raii::Device& device)
{
  // Note:
  //  Slang refelection API could help implementing a flexible layout
  //  binding for different pipeline.
  vk::DescriptorSetLayoutBinding uBufferLayoutBinding = {
    .binding            = 0,                                  // Binding slot: 0 by default
    .descriptorType     = vk::DescriptorType::eUniformBuffer, // Resource type = uniform buffer / constant buffer
    .descriptorCount    = 1,                                  // Only one value to assign
    .stageFlags         = vk::ShaderStageFlagBits::eVertex,   // Used in the vertex shade stage only.
    .pImmutableSamplers = nullptr                             // "relevant for image sampling related descriptors,"
  };

  vk::DescriptorSetLayoutCreateInfo layoutInfo = {
    .bindingCount = 1,
    .pBindings    = &uBufferLayoutBinding
  };

  return vk::raii::DescriptorSetLayout(device, layoutInfo);
}

/**
 * 
 */
vk::raii::PipelineLayout Optim::CreatePipelineLayout(const vk::raii::Device& device, const vk::raii::DescriptorSetLayout& descriptorSetLayout)
{
  assert(descriptorSetLayout != nullptr && "[VulkanRHI] assertion failed: the 'descriptorSetLayout' object creatation failed and reference is null");

  vk::PipelineLayoutCreateInfo pipelineLayoutInfo = {
    .setLayoutCount         = 1,
    .pSetLayouts            = &*descriptorSetLayout,
    .pushConstantRangeCount = 0
  };

  return vk::raii::PipelineLayout(device, pipelineLayoutInfo);
}

/**
 * 
 */
vk::raii::DescriptorPool Optim::CreateDescriptorPool(const vk::raii::Device& device)
{
  constexpr uint32 MAX_FRAMES_IN_FLIGHT = 2;

  vk::DescriptorPoolSize poolSize = {
    .type            = vk::DescriptorType::eUniformBuffer,
    .descriptorCount = MAX_FRAMES_IN_FLIGHT // Allocate for each frame
  };

  vk::DescriptorPoolCreateInfo poolInfo = {
    .flags         = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
    .maxSets       = MAX_FRAMES_IN_FLIGHT,
    .poolSizeCount = 1,
    .pPoolSizes    = &poolSize
  };

  return vk::raii::DescriptorPool(device, poolInfo);
}

/**
 * 
 */
std::vector<vk::raii::DescriptorSet> Optim::CreateDescriptorSets(const vk::raii::Device& device, const vk::raii::DescriptorPool& descriptorPool, const vk::raii::DescriptorSetLayout& descriptorSetLayout)
{
  constexpr uint32 MAX_FRAMES_IN_FLIGHT = 2;
#ifndef NDEBUG
  // Assert descriptor pool is valid at this point.
  assert(descriptorPool != nullptr && "[VulkanRHI - Renderer::CreateDescriptorSets()] assertion failed: the 'descriptorPool' object is null");
  assert(descriptorSetLayout != nullptr && "[VulkanRHI - Renderer::CreateDescriptorSets()] assertion failed: the 'descriptorSetLayout' object is null");
#endif
  std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, *descriptorSetLayout);

  vk::DescriptorSetAllocateInfo allocInfo = {
    .descriptorPool     = descriptorPool,
    .descriptorSetCount = static_cast<uint32_t>(layouts.size()),
    .pSetLayouts        = layouts.data()
  };

  return device.allocateDescriptorSets(allocInfo);
}
