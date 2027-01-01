param([switch]$Cuda)
$ErrorActionPreference='Stop'
$flags = @()
if ($Cuda) {
    if (!$env:CUDA_PATH) { throw "Set CUDA_PATH to your CUDA toolkit directory" }
    $flags = @('-DMELODY_CUDA', "-I$env:CUDA_PATH/include", "$env:CUDA_PATH/lib/x64/cuda.lib", "$env:CUDA_PATH/lib/x64/nvrtc.lib")
}
gcc -std=c11 -O3 -shared -Isrc/core "-fopt-info-vec-optimized=build/tensor-vectorization.txt" platform/tensor/tensor.c -o build/tensor.mdyext @flags
if ($LASTEXITCODE) { throw 'Tensor extension build failed' }
