# FSR on the Vulkan path and Partial Graphics Programs (2026-12-03)

Two items from the December platform scan (Agility SDK 1.620, FSR SDK 2.4). Both are parked; this
note keeps the reasons and what would change the decision.

## FSR 3.1 / 4 on the Vulkan path

What exists: temporal upscaling (FSR 3.1, FSR 4, DLSS) and FSR frame generation run only on
Direct3D 12 (SDK patches 0002, 0072, 0074), through AMD's signed DX12 DLLs. FSR SDK 2.4.0 ships
`amd_fidelityfx_loader_vk.dll`, `amd_fidelityfx_upscaler_vk.dll` and
`amd_fidelityfx_framegeneration_vk.dll` at feature parity with DX12.

Who would gain:

- Windows players who switch PC Options > Graphics API to Vulkan. Direct3D 12 is the default and
  already has every upscaler, so this is a small group.
- Native Linux and SteamOS players would gain the most, but the VK DLLs are Windows PE files: they
  do not load in the native Linux build. Under Proton the D3D12 path (vkd3d-proton) already runs the
  FSR 3.1 DX12 DLL.
- Android uses Vulkan and has SGSR/FSR 1 present effects; AMD ships no ARM build.

Cost: the ffx API is backend-neutral, so the upscaler half mirrors the DX12 code (wrap `VkImage`s,
record into the Vulkan command buffer, barriers around the dispatch). Frame generation on Vulkan
needs the FSR swap chain replacement (`ffxCreateContextDescFrameGenerationSwapChainVK`), which
reaches into the Vulkan presenter. Roughly two days for the upscaler, two or three more for frame
generation, plus testing on a GPU we do not have for FSR 4 on Vulkan.

Decision: not now. Revisit if players ask for FSR on Vulkan on Windows, or for native Linux, where
the route is the open-source FSR 3.1 shaders (FidelityFX SDK 1.1.x, MIT) built into
`librexgpu-xenos.so`, not AMD's DLLs.

## Partial Graphics Programs (Agility SDK 1.620)

What it is: compile vertex and pixel stages once and link them into a pipeline quickly, instead of
compiling each full pipeline. Reported support today: AMD Radeon RX 7000/9000 only
(`D3D12_FEATURE_PARTIAL_GRAPHICS_PROGRAMS`, tier 1.0), through the generic-program state-object
path.

Data from the 2026-12-03 baseline (`out/perf/20261203-baseline-native`, empty shader cache, menu
and chapters 1, 5, 16): 558 pipelines were built during play, on background threads; 18 frames in
about seven minutes took more than 50 ms. Pipelines are created asynchronously (draws wait or are
skipped until ready, SDK 0102) and kept in the shader storage plus `ID3D12PipelineLibrary`, so a
second session loads them instead of compiling.

So the feature would only shorten the first session's background compiles on RDNA 3/4, while
moving pipeline creation to a second, state-object based path in the D3D12 backend. The measured
bottleneck is elsewhere (the busiest guest thread is CPU-bound; see the CPU affinity change).

Decision: not now. Revisit if first-session hitches show up in player reports with logs that point
at pipeline creation, and if NVIDIA/Intel drivers expose the tier too.
