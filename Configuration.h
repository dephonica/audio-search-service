#pragma once

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"

#define PCMTYPE         float
#define FFTW(X)         fftwf_##X

namespace dePhonica
{
    static bool IsDebug = true;
}

#pragma GCC diagnostic pop
