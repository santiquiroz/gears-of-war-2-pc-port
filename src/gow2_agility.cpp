// The D3D12 loader reads these exports from the process exe and loads D3D12\D3D12Core.dll (Agility SDK) instead of the Windows built-in runtime; if the file is missing or Windows is too old it uses the built-in one.
extern "C" {
__declspec(dllexport) extern const unsigned int D3D12SDKVersion = 620;
__declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\";
}
