/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <vector>
#include <cstddef>

#include "Configuration.h"
#include "WindowFunctionTypes.h"

namespace dePhonica::Dsp {

    class WindowFunctions
    {
    private:
        WindowFunctionTypes windowType_;

        double scale_;
        std::vector<PCMTYPE> windowData_;

        void GenerateSquare(size_t windowSize);
        void GenerateHamming(size_t windowSize);
        void GenerateBlackman(size_t windowSize);

    public:
        WindowFunctions(WindowFunctionTypes windowType, size_t windowSize);

        void Reset(WindowFunctionTypes windowType, size_t windowSize);

        void Apply(std::vector<PCMTYPE>& processingBuffer, PCMTYPE gain = 1.0) const;

        size_t GetWindowSize() const { return windowData_.size(); }

        WindowFunctionTypes GetWindowType() const { return windowType_; }

        double GetScale() const { return scale_; }

        const std::vector<PCMTYPE>& GetWindowData() const { return windowData_; }
    };

} // namespace dePhonica::Fir
