#pragma once

#include "Core/CoreMinimal.h"
#include <string>
#include <vector>

namespace Optim::Shaders
{

struct EntryPoint
{
  enum class EType
  {
    Undefined,
    Vertex,
    Fragment,
    Pixel = Fragment // Alias
  };

  EType       type;
  std::string name;
  // Are return type and parameters relevent for reflection ?
};

struct ResourceBind
{
  enum class EType
  {
    Undefined,
    ConstantBuffer,
    Texture,
    Sampler
    // Other 
  };

  EType type;         // The type of the bind resource
  int32 binding;      // Binding slot
  int32 space;        // Space index (also called 'set' on Vulkan)
  int32 byteSize;     // The byte size of the underlying type.
  int32 elementCount; // Element count for array resources
};

/**
 * 
 */
struct ShaderReflectionData
{
  std::string               name;
  std::string               path;
  std::vector<EntryPoint>   entryPoints;
  std::vector<ResourceBind> resourceBinds;
};

void RHI_API CompileShaders();

}