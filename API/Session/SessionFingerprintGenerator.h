/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef SESSIONFINGERPRINTGENERATOR_H
#define SESSIONFINGERPRINTGENERATOR_H

#include "Configuration.h"
#include "Engine/MusicSettings.h"
#include "SessionFingerprintWorker.h"

namespace dePhonica::Core::Api {

using namespace dePhonica::Core;
using namespace dePhonica::Buffers;
using namespace dePhonica::MusicSearch;

class SessionFingerprintGenerator
{
private:
    const size_t GenerationOffsetRangeSamples = 20000;
    const size_t GenerationOffsetStepSamples = 757;

    const MusicSettings& musicSettings_;

    uint8_t** sessionPeaksMapping_;
    uint8_t** sessionPeaksMappingProcessed_;

    std::function<void(const QString& message)> Log;

    std::vector<SessionFingerprintWorker> fingerprintWorkers_;

public:
    SessionFingerprintGenerator(const MusicSettings& musicSettings, std::function<void(const QString& message)> logFunction)
        : musicSettings_(musicSettings)
        , Log(logFunction)
        , fingerprintWorkers_(1 + GenerationOffsetRangeSamples / GenerationOffsetStepSamples)
    {
        // Allocate session peaks mapping
        sessionPeaksMapping_ = new uint8_t*[musicSettings_.FrequencyPoints];
        sessionPeaksMappingProcessed_ = new uint8_t*[musicSettings_.FrequencyPoints];

        for (uint32_t n = 0; n < musicSettings_.FrequencyPoints; n++)
        {
            sessionPeaksMapping_[n] = new uint8_t[musicSettings_.MaxFragmentChunkIndex];
            sessionPeaksMappingProcessed_[n] = new uint8_t[musicSettings_.MaxFragmentChunkIndex];
        }

        Cleanup();
    }

    ~SessionFingerprintGenerator()
    {
        // Release session peaks mapping
        for (uint32_t n = 0; n < musicSettings_.FrequencyPoints; n++)
        {
            delete[] sessionPeaksMapping_[n];
            delete[] sessionPeaksMappingProcessed_[n];
        }

        delete[] sessionPeaksMapping_;
        delete[] sessionPeaksMappingProcessed_;
    }

    void Cleanup()
    {
        for (uint32_t n = 0; n < musicSettings_.FrequencyPoints; n++)
        {
            memset(sessionPeaksMapping_[n], 0, musicSettings_.MaxFragmentChunkIndex);
            memset(sessionPeaksMappingProcessed_[n], 0, musicSettings_.MaxFragmentChunkIndex);
        }
    }

    const std::vector<PeakDescription> GenerateFingerprint(SingleBuffer<PCMTYPE>& inputBuffer)
    {
        size_t chunksCount = static_cast<size_t>(inputBuffer.DataLengthSeconds() / static_cast<double>(musicSettings_.SliceDurationSeconds -
                                                                                                       musicSettings_.SliceOverlapSeconds));

        SingleBuffer<PCMTYPE> processingBuffer("Processing buffer", inputBuffer.DataLengthSamples() + 32);

        uint32_t stepsCounter = 0;

        for (size_t offset = 0, workerIndex = 0; offset < GenerationOffsetRangeSamples;
             offset += GenerationOffsetStepSamples, workerIndex++, stepsCounter++)
        {
            processingBuffer.Copy(inputBuffer.BufferData().data() + offset,
                                  inputBuffer.DataLengthSamples() - offset,
                                  inputBuffer.SampleRate());

            fingerprintWorkers_[workerIndex].Run(processingBuffer);
        }

        for (size_t offset = 0, workerIndex = 0; offset < GenerationOffsetRangeSamples;
             offset += GenerationOffsetStepSamples, workerIndex++)
        {
            fingerprintWorkers_[workerIndex].wait();

            auto fragmentPeaks = fingerprintWorkers_[workerIndex].PeaksCollection();

            uint32_t chunkOffset = static_cast<double>(offset) / inputBuffer.SampleRate() /
                                   static_cast<double>(musicSettings_.SliceDurationSeconds - musicSettings_.SliceOverlapSeconds);

            for (const auto& peak : fragmentPeaks)
            {
                sessionPeaksMapping_[peak.BandIndex][peak.ChunkIndex + chunkOffset]++;
            }
        }

        Log("2. Collecting fingerprint hashes.");

        std::vector<PeakDescription> resultPeaks;

        for (size_t n = 0; n < musicSettings_.FrequencyPoints; n++)
        {
            const auto* bandVector = sessionPeaksMapping_[n];
            auto* bandVectorProcessed = sessionPeaksMappingProcessed_[n];

            for (size_t m = 0; m < chunksCount; m++)
            {
                if (bandVectorProcessed[m] == 0)
                {
                    if (bandVector[m] > stepsCounter / 2)
                    {
                        bandVectorProcessed[m] = 1;
                        resultPeaks.emplace_back(m, n, musicSettings_.PeakCutoffThresholdDb);
                    }
                }
            }
        }

        return resultPeaks;
    }
};

} // namespace dePhonica::Core::Api

#endif // SESSIONFINGERPRINTGENERATOR_H
