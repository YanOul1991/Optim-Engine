#pragma once


#include "Core/CoreMinimal.h"
#include "Core/Debug/Debug.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <vector>

#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#define VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS

#if defined(__INTELISENSE__) || !defined(USE_CPP20_MODULES)
#  include <vulkan/vulkan_raii.hpp>
#else
#  import vulkan_hpp
#endif

// Since using vk::raii all wrapper objects always define the same constructors and 
// assignement opeators, wrap them in helper macro.
#define OPTIM_VK_RAII_TYPE(_CLASS_)             \
  _CLASS_()                          = default; \
  ~_CLASS_()                         = default; \
  _CLASS_(_CLASS_&&)                 = default; \
  _CLASS_& operator=(_CLASS_&&)      = default; \
  _CLASS_(const _CLASS_&)            = delete;  \
  _CLASS_& operator=(const _CLASS_&) = delete;  \
  _CLASS_(std::nullptr_t){};

namespace OE::VK
{

constexpr uint32 VULKAN_API_VERSION = vk::ApiVersion14;

#if defined(NDEBUG)
constexpr bool ENABLE_VALIDATION_LAYERS = false;
#else
constexpr bool ENABLE_VALIDATION_LAYERS = true;
#endif

constexpr int32 MAX_FRAMES_IN_FLIGHT = 2;

constexpr vk::ApplicationInfo GetApplicationInfoStruct()
{
  vk::ApplicationInfo appInfo;
  appInfo.pApplicationName   = "Vulkan Learning";
  appInfo.applicationVersion = VK_MAKE_VERSION(0, 0, 1);
  appInfo.pEngineName        = "Optim Engine";
  appInfo.engineVersion      = VK_MAKE_VERSION(0, 0, 1);
  appInfo.apiVersion         = VULKAN_API_VERSION;
  return appInfo;
}

} // namespace OE::VK

struct Vertex
{
  glm::vec2 position;
  glm::vec3 color;

  static vk::VertexInputBindingDescription GetBindingDescription()
  {
    return {.binding = 0, .stride = sizeof(Vertex), .inputRate = vk::VertexInputRate::eVertex };
  }

  static std::array<vk::VertexInputAttributeDescription, 2> GetAttributeDescription()
  {
    return{{
      {.location = 0, .binding =0, .format = vk::Format::eR32G32Sfloat, .offset = offsetof(Vertex, position)},
      {.location = 1, .binding =0 , .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, color)}
    }};
  }
};

struct UniformBufferObject
{
  glm::mat4 model;
  glm::mat4 view;
  glm::mat4 proj;
};

namespace OE::VK::TEST
{

inline std::vector<Vertex> square_vertices = {
  { { -0.5f, -0.5f }, { 1.0f, 0.0f, 0.0f } },
  {  { 0.5f, -0.5f }, { 0.0f, 1.0f, 0.0f } },
  {   { 0.5f, 0.5f }, { 0.0f, 0.0f, 1.0f } },
  {  { -0.5f, 0.5f }, { 1.0f, 1.0f, 1.0f } }
};
inline std::vector<uint32> square_indices = {
  0, 1, 2, 2, 3, 0
};

} // namespace OE::VK::TEST
