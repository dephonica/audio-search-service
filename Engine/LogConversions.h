/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <cmath>
#include <limits>

namespace dePhonica::Math {

class LogConversions
{
public:
    static double ValueToDecibels(double value) { return 20 * std::log10(value + std::numeric_limits<double>::epsilon()); }
    static double DecibelsToValue(double db) { return std::pow(10.0, db / 20); }

    static float ValueToDecibels(float value) { return 20 * std::log10(value + std::numeric_limits<float>::epsilon()); }
    static float DecibelsToValue(float db) { return std::pow(10.f, db / 20); }
};

} // namespace dePhonica::Math
