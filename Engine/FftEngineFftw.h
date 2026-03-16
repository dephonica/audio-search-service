/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <complex>
#include <iostream>
#include <vector>

#include "Configuration.h"
#include "fftw/fftw3.h"

namespace dePhonica::Dsp {

class FftEngine
{
private:
    std::vector<PCMTYPE> cpuRealBuffer_;
    std::vector<FFTW(complex)> cpuComplexBuffer_;

    FFTW(plan)
    planForwardCpu_, planBackwardCpu_;

    std::vector<std::complex<PCMTYPE>> convolutionBuffer_;
    std::vector<std::complex<PCMTYPE>> convolutionKernel_;

public:
    explicit FftEngine(size_t fftSize);
    ~FftEngine();

    void ExecuteR2C(const std::vector<PCMTYPE>& realBuffer, std::vector<std::complex<PCMTYPE>>& complexBuffer);
    void ExecuteC2R(const std::vector<std::complex<PCMTYPE>>& complexBuffer, std::vector<PCMTYPE>& realBuffer);

    void SetConvolutionKernel(const std::vector<std::complex<PCMTYPE>>& complexKernel);
    void ExecuteConvolution(const std::vector<PCMTYPE>& realInput, std::vector<PCMTYPE>& realOutput);

    size_t GetFFTSize() const { return cpuRealBuffer_.size(); }
    size_t GetComplexSize() const { return cpuComplexBuffer_.size(); }
};

} // namespace dePhonica::Dsp
