// make_audio <folder>: writes S_*.wav from Sim/TorchSynth.cpp. Built and run by Tools/check.sh.
#include "../Source/LastTorch/Sim/TorchSynth.h"
#include <cstdio>
#include <fstream>

int main(int argc, char** argv)
{
	if (argc < 2) return 1;
	for (const Torch::SoundClip& C : Torch::MakeSounds())
	{
		std::ofstream F(std::string(argv[1]) + "/S_" + C.Id + ".wav", std::ios::binary);
		const uint32_t Bytes = static_cast<uint32_t>(C.Samples.size() * 2);
		auto U32 = [&F](uint32_t V) { F.write(reinterpret_cast<const char*>(&V), 4); };
		auto U16 = [&F](uint16_t V) { F.write(reinterpret_cast<const char*>(&V), 2); };
		F.write("RIFF", 4); U32(36 + Bytes); F.write("WAVEfmt ", 8); U32(16); U16(1); U16(1); U32(Torch::SoundRate); U32(Torch::SoundRate * 2); U16(2); U16(16); F.write("data", 4); U32(Bytes);
		F.write(reinterpret_cast<const char*>(C.Samples.data()), Bytes);
		std::printf("S_%s.wav %.2f s\n", C.Id, static_cast<double>(C.Samples.size()) / Torch::SoundRate);
	}
	return 0;
}
