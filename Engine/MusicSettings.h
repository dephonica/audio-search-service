/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <stdint.h>

#include <vector>

#include "WindowFunctionTypes.h"
#include "Configuration/Configuration.h"

using namespace dePhonica::Dsp;

namespace dePhonica::MusicSearch
{
	class MusicSettings
	{
	public:
        QString trackListFileName = Configuration::instance().Get("trackListFileName", "hashedTracks.list");

        const int FingerprintVersion = 302;
        const int FingerprintHashVersion = 104;

        const double TargetSampleRate = 16000;

        const double SliceDurationSeconds = 0.05;
        const double SliceOverlapSeconds = 0.035;

        const size_t FftSize = 4096;

		// Surface2D direct
        const size_t LowerFrequency = 50;
        const size_t FrequencyPoints = 1024;

        const WindowFunctionTypes WindowFunctionType = WindowFunctionTypes::Hamming;

        const double PeakCutoffThresholdDb = 3;

		// ... Razor settings
        const double GravitationDbPerSec = 1.8;
        const size_t MaxPeaksPerChunk = 50;

        // Pairing
        const uint8_t PeaksMultiplicator = 1;
        const uint16_t MaxPeaksPerLutHash = 8;
        const uint32_t LutHashCount = 1 << 22;

        // Inverted index
        const uint32_t MaxSearchFragmentLengthSeconds = 20;
        const uint32_t MaxFragmentChunkIndex = (MaxSearchFragmentLengthSeconds + 1) / (SliceDurationSeconds - SliceOverlapSeconds);
        const uint32_t SearchHistogrammIndexingStageReduction = 8;
        const uint32_t SearchHistogrammSearchStageReduction = 32;
	};
}
