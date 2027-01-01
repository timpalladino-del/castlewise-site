#include "TorchTypes.h"

namespace Torch
{
	std::string Thousands(long long n)
	{
		std::string S = std::to_string(n < 0 ? -n : n);
		for (int i = static_cast<int>(S.size()) - 3; i > 0; i -= 3) S.insert(static_cast<size_t>(i), ",");
		return n < 0 ? "-" + S : S;
	}
}
