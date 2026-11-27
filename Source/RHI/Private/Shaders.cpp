#include "RHI/Shaders.h"

#include "Core/CoreMinimal.h"
#include "Core/Debug/Debug.h"
#include "slang.h"
// slang.h first
#include "slang-com-helper.h"
#include "slang-com-ptr.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <vector>

static constexpr size_t            SPIRV_TARGET_INDEX   = 0;
static constexpr size_t            DXIL_TARGET_INDEX    = 1;
static constexpr const char* const SPRIV_TARGET_PROFILE = "spriv_1_5";
static constexpr const char* const DXIL_TARGET_PROFILE  = "sm_6_7";

static constexpr std::string ToString(SlangStage stage)
{
#define CASE(TAG)                                               \
  case SlangStage::SLANG_STAGE_##TAG: return std::string(#TAG);
  switch (stage) {
    CASE(NONE)
    CASE(VERTEX)
    CASE(HULL)
    CASE(DOMAIN)
    CASE(GEOMETRY)
    CASE(FRAGMENT)
    CASE(COMPUTE)
    CASE(RAY_GENERATION)
    CASE(INTERSECTION)
    CASE(ANY_HIT)
    CASE(CLOSEST_HIT)
    CASE(MISS)
    CASE(CALLABLE)
    CASE(MESH)
    CASE(AMPLIFICATION)
    CASE(DISPATCH)
  default: return std::string("UNKOWN STAGE");
  }
#undef CASE
}

/**
 * Get a list of all slang modules located in the Shader directory
 */
static std::vector<std::string> GetShaderModulesList()
{
  std::vector<std::string> output;

  // Path starts at running directory as default.
  std::filesystem::path dir("Shaders");

  std::vector<std::filesystem::directory_entry> slangModules;

  if (!std::filesystem::exists(dir) || !std::filesystem::is_directory(dir)) {
    Debug::PrintWarning("Warning: | Could not find the requested directory for shaders");
    return output;
  }

  for (const auto& entry : std::filesystem::directory_iterator(dir)) {
    if (entry.path().extension().string() == ".slang") {
      output.push_back(entry.path().stem().string().c_str());
    }
  }

  return output;
}

/**
 * Capabilities profile documentation:
 * https://docs.shader-slang.org/en/latest/external/slang/docs/user-guide/a3-01-reference-capability-profiles.html
 */

void Optim::Shaders::CompileShaders()
{
  using namespace Slang;

  // Global session initialization

  ComPtr<slang::IGlobalSession> globalSession;
  ComPtr<slang::ISession>       session;

  slang::createGlobalSession(globalSession.writeRef());

#ifndef NDEBUG
  assert(globalSession != nullptr && "Assertion failed - Could not initialize slang global session");
#endif

  slang::TargetDesc targetDesc[2] = {};
  // First target Vulkan/Spirv
  targetDesc[SPIRV_TARGET_INDEX].format  = SlangCompileTarget::SLANG_SPIRV; // Output format
  targetDesc[SPIRV_TARGET_INDEX].profile = globalSession->findProfile(SPRIV_TARGET_PROFILE);
  // Second target: DirectX/DXIL
  targetDesc[DXIL_TARGET_INDEX].format  = SlangCompileTarget::SLANG_DXIL;
  targetDesc[DXIL_TARGET_INDEX].profile = globalSession->findProfile(DXIL_TARGET_PROFILE);

  slang::SessionDesc sessionDesc      = {};
  sessionDesc.targets                 = targetDesc;
  sessionDesc.targetCount             = 2;
  sessionDesc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;

  // Preprosessor macros
  // slang::PreprocessorMacroDesc preprocessorMacros[] = {
  // };
  // sessionDesc.preprocessorMacros = preprocessorMacros;
  // sessionDesc.preprocessorMacroCount = std::size(preprocessorMacros);

  // Compiler options
  slang::CompilerOptionEntry compilerOptions[] = {
    { slang::CompilerOptionName::EmitSpirvDirectly,
     { slang::CompilerOptionValueKind::Int, 1, 0, nullptr, nullptr } }
  };
  sessionDesc.compilerOptionEntries    = compilerOptions;
  sessionDesc.compilerOptionEntryCount = std::size(compilerOptions);

  // Search paths
  const char* searchPaths[] = {
    "Shaders"
  };

  sessionDesc.searchPaths     = searchPaths;
  sessionDesc.searchPathCount = std::size(searchPaths);

  // Initalize the compilation session.
  globalSession->createSession(sessionDesc, session.writeRef());

  std::vector<ComPtr<slang::IModule>> listShaderModules;
  std::vector<ComPtr<slang::IBlob>>   listSprivCodes;
  ComPtr<slang::IBlob>                diagnostics;

  auto modules = GetShaderModulesList();

  if (modules.empty()) {
    Debug::PrintWarning("No shader module was found.");
    return;
  }

  // Initalize modules
  for (int i = 0; i < modules.size(); i++) {
    auto shaderModule = session->loadModule(modules[i].c_str(), diagnostics.writeRef());

    if (!shaderModule) {
      Debug::PrintWarning("Could not load shader module :{}. Error message: {}", modules[i], (const char*)diagnostics->getBufferPointer());
      continue;
    }

    // Get entry points information.
    // for (int i = 0; i < shaderModule->getDefinedEntryPointCount(); i++) {
    //   ComPtr<slang::IEntryPoint> entryPointData;
    //   shaderModule->getDefinedEntryPoint(i, entryPointData.writeRef());
    //   auto layout     = entryPointData->getLayout(SPIRV_TARGET_INDEX, diagnostics.writeRef());
    //   auto reflection = entryPointData->getFunctionReflection();
    //   if (layout && layout->getEntryPointCount() > 0) {
    //     auto* reflectedEntryPoint = layout->getEntryPointByIndex(0);
    //     auto  stage               = reflectedEntryPoint->getStage();
    //     std::string strStage;
    //     if (stage == SLANG_STAGE_VERTEX) {
    //       strStage = "Vertex";
    //     }
    //     else if (stage == SLANG_STAGE_FRAGMENT) {
    //       strStage = "Fragment";
    //     }
    //     else {
    //       strStage = "Unknown";
    //     }
    //     Debug::PrintLn("Function: {}; Stage: {}", reflection->getName(), strStage);
    //   }
    // }
    
    listShaderModules.emplace_back(shaderModule);
  }

  Debug::PrintLn("{} modules have been initialized.", listShaderModules.size());
}
