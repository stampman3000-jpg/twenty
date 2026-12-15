// Use the same cable ordering and fan-out rules as the live instrument.
#include "../dsp/PatchRouter.h"
#include <iostream>

int main()
{
    int src, colour;
    while (std::cin >> src)
    {
        at20::PatchRouter router;
        for (int i = 0; i < at20::kNumInputJacks; ++i)
        {
            if (i && !(std::cin >> src)) return 1;
            if (!(std::cin >> colour)) return 1;
            router.setInputSourceChoice (i, src, colour);
        }
        for (int j = 0; j < at20::kNumJacks; ++j)
            std::cout << router.visualFrameForJack (j) << ' ';
        std::cout << '\n';
    }
}
