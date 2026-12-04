/**
 * DOCUMENTATION REFERENCES:
 * 
 * Slang Compilation API:
 * https://docs.shader-slang.org/en/latest/compilation-api.html#using-the-slang-compilation-api
 * 
 * Slang capabilities profile:
 *  https://docs.shader-slang.org/en/latest/external/slang/docs/user-guide/a3-01-reference-capability-profiles.html
 * 
 * 
 * NOTES:
 * Composition implementation:
 *  For now, shaders are self-contained in single modules and the renderer
 *  (as of 2026-11-30) does not need multi-module linking or shader permutations.
 *  Skipping createCompositeComponentType for now; revisit when support for
 *  pluggable modules, link-time specialization, or shader permutations is needed.
 * 
 * Data structure:
 *  Considering making a persistent object to abstract the slang session.
 *  With the persistent object, then instanciate modules.
 * 
 * DXIL compilation issues:
 *  DXIL requires to create composite modules for entry points to be linked 
 *  together unlike SPIRV. Each entry point kernel code must be compiled into
 *  its own file.
 *  
 */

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

static constexpr SlangInt    SPIRV_TARGET_INDEX   = 0;
static constexpr SlangInt    DXIL_TARGET_INDEX    = 1;
static constexpr const char* SPRIV_TARGET_PROFILE = "spirv_1_5";
static constexpr const char* DXIL_TARGET_PROFILE  = "sm_6_5";

struct ShaderModule 
{
  std::string                          name;
  Slang::ComPtr<slang::IModule>        mod;
  Slang::ComPtr<slang::IComponentType> composedProgram;
  Slang::ComPtr<slang::IComponentType> linkedProgram;
  Slang::ComPtr<slang::IBlob>          sprivCode;
  Slang::ComPtr<slang::IBlob>          dxilCode;
};

/**
 * Get a list of all slang modules located in the `/Shader` directory in the 
 * executable's working directory.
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

  slang::TargetDesc targetDesc[] = {
    {
      .format = SlangCompileTarget::SLANG_SPIRV, 
      .profile = globalSession->findProfile(SPRIV_TARGET_PROFILE), 
      .flags = SLANG_TARGET_FLAG_GENERATE_WHOLE_PROGRAM
    },
    {.format = SlangCompileTarget::SLANG_DXIL,  
      .profile = globalSession->findProfile(DXIL_TARGET_PROFILE), 
      .flags = SLANG_TARGET_FLAG_GENERATE_WHOLE_PROGRAM
    }
  };

  if (targetDesc[SPIRV_TARGET_INDEX].profile == SlangProfileID::SLANG_PROFILE_UNKNOWN) {
    Debug::PrintWarning("Target profile [{}] not found", SPRIV_TARGET_PROFILE);
  }
  if (targetDesc[DXIL_TARGET_INDEX].profile == SlangProfileID::SLANG_PROFILE_UNKNOWN) {
    Debug::PrintWarning("Target profile [{}] not found", DXIL_TARGET_PROFILE);
  }
  
  slang::SessionDesc sessionDesc      = {};
  sessionDesc.targets                 = targetDesc;
  sessionDesc.targetCount             = std::size(targetDesc);
  sessionDesc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;

  // Preprosessor macros
  slang::PreprocessorMacroDesc preprocessorMacros[] = {
    {"MACRO_NAME", "MACRO_VALUE"}
  };
  sessionDesc.preprocessorMacros = preprocessorMacros;
  sessionDesc.preprocessorMacroCount = std::size(preprocessorMacros);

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
  ComPtr<slang::IBlob>                       diagnostics;
  
  std::vector<std::string> modulesPaths = GetShaderModulesList();
  
  if (modulesPaths.empty()) {
    Debug::PrintWarning("No shader module was found.");
    return;
  }

  // List of all modules to load.
  std::vector<ShaderModule> modules;
  modules.reserve(modulesPaths.size());

  // Load modules
  for (std::string_view mod : modulesPaths) {
    modules.emplace_back();
    modules.back().name = mod;
    modules.back().mod  = session->loadModule(mod.data(), diagnostics.writeRef());

    if(modules.back().mod == nullptr) {
      modules.pop_back();
      Debug::PrintWarning("Failed to load module [{}]", mod);
    }
  }

  Debug::PrintLn("{} modules have been initialized.", modules.size());

  // Could compare the loaded modules to the defined path to give more accurate
  // information on what modules failed to be loaded.
  if(modules.empty()) {
    Debug::PrintWarning("Could not load any module.");
    return;
  }

  // Compose modules into a single program.
  for(auto& mod : modules) {    
    // Get all entry points for the module.
    auto entryPointsCount = mod.mod->getDefinedEntryPointCount();

    std::vector<slang::IComponentType*> components;
    components.reserve(entryPointsCount + 1);
    components.emplace_back(mod.mod);

    for(SlangInt i = 0; i < entryPointsCount; i++) {
      ComPtr<slang::IEntryPoint> entryPoint;
      mod.mod->getDefinedEntryPoint(i, entryPoint.writeRef());
      components.emplace_back(entryPoint);
    }

    auto result = session->createCompositeComponentType(components.data(), components.size(), mod.composedProgram.writeRef(), diagnostics.writeRef());
    if(SLANG_FAILED(result)) {
      Debug::PrintWarning("Failed to create composite component type for module {}. Diagnostics message: {}", mod.name, (const char*)diagnostics->getBufferPointer());
    }
  }
  
  Debug::PrintLn("Composed {} modules into composite programs.", modules.size());

  // Link programs for each module.
  for(auto& mod : modules) {
    auto result = mod.composedProgram->link(mod.linkedProgram.writeRef(), diagnostics.writeRef());
    if(SLANG_FAILED(result)) {
      Debug::PrintWarning("Failed to link module {}. Diagnostics message: {}", mod.name, (const char*)diagnostics->getBufferPointer());
    }
  }

  Debug::PrintLn("Compiling modules to target kernel code...");

  // Get target code and output to Shaders directory.
  for(auto& mod : modules) {
    // SPRIV target code.
    if(mod.linkedProgram == nullptr) {
      Debug::PrintWarning("Skipping module {} as it was not linked successfully.", mod.name);
      continue;
    }

    auto result = mod.linkedProgram->getTargetCode(SPIRV_TARGET_INDEX, mod.sprivCode.writeRef(), diagnostics.writeRef());
    if(SLANG_FAILED(result)) {
      Debug::PrintWarning("Failed to generate SPRIV target kernel code for module {}. Diagnostics message: {}", mod.name, (const char*)diagnostics->getBufferPointer());
      continue;
    }

    // Output SPRIV kernel code.
    std::string   outputSprivFileName = "Shaders/" + std::string(mod.name) + ".spv";
    std::ofstream outputFile(outputSprivFileName, std::ios::binary);
    if (!outputFile) {
      Debug::PrintWarning("Failed to open output file: {}", outputSprivFileName);
      continue;
    }
    outputFile.write(reinterpret_cast<const char*>(mod.sprivCode->getBufferPointer()), mod.sprivCode->getBufferSize());
    outputFile.close();

    // DXIL requires to get the target code for each entry point.
    // Use the linked program to get layout.
    auto entryPointsCount = mod.linkedProgram->getLayout(DXIL_TARGET_INDEX, diagnostics.writeRef())->getEntryPointCount();
    Debug::PrintLn("Module {} has {} entry points for DXIL target code.", mod.name, entryPointsCount);

    for(SlangUInt i = 0; i < entryPointsCount; i++) {
      // Get entry point reflection data.
      auto entryPoint = mod.linkedProgram->getLayout(DXIL_TARGET_INDEX, diagnostics.writeRef())->getEntryPointByIndex(i);
      auto entryPointName = entryPoint->getName();
      ComPtr<slang::IBlob> dxilCode;

      result = mod.linkedProgram->getEntryPointCode(i, DXIL_TARGET_INDEX, dxilCode.writeRef(), diagnostics.writeRef());
      if(SLANG_FAILED(result)) {
        Debug::PrintWarning("Failed to generate DXIL target kernel code for module {} entry point {}. Diagnostics message: {}", mod.name, entryPointName, (const char*)diagnostics->getBufferPointer());
        continue;
      }

      // Output DXIL kernel code.
      std::string   outputDxilFileName = "Shaders/" + std::string(mod.name) + "_" + std::string(entryPointName) + ".dxil";
      std::ofstream outputDxilFile(outputDxilFileName, std::ios::binary);
      if (!outputDxilFile) {
        Debug::PrintWarning("Failed to open output file: {}", outputDxilFileName);
        continue;
      }
      outputDxilFile.write(reinterpret_cast<const char*>(dxilCode->getBufferPointer()), dxilCode->getBufferSize());
      outputDxilFile.close();
    }
  }
}
