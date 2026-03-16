/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <unordered_map>

#include "MusicSettings.h"
#include "PeakDetector.h"
#include "Surface2dDirect.h"

namespace dePhonica::MusicSearch {
class Fingerprinter
{
private:
    MusicSettings settings_;

    Surface2dDirect surface2D_;
    PeakDetector peakDetector_;

    std::vector<uint64_t> hashes_;

    void SortPeaks(std::vector<PeakDescription>& peaks)
    {
        std::sort(peaks.begin(), peaks.end(), [](const auto& magnitudeOne, const auto& magnitudeTwo) {
            return magnitudeTwo.PeakCutoffDb < magnitudeOne.PeakCutoffDb;
        });
    }

public:
    Fingerprinter(MusicSettings musicSettings)
        : settings_(musicSettings)
        , surface2D_(settings_)
        , peakDetector_(settings_)
    {
    }

    ~Fingerprinter() {}

    const std::vector<PeakDescription>& PeaksCollection() { return peakDetector_.PeaksCollection(); }

    void Generate(BaseBuffer<PCMTYPE>& sourceAudio)
    {
        if (sourceAudio.SampleRate() != settings_.TargetSampleRate)
        {
            printf("Invalid samplerate: %f instead of %f\n", sourceAudio.SampleRate(), settings_.TargetSampleRate);
            throw MusicException("Unexpected samplerate of input audio buffer");
        }

        surface2D_.Push(sourceAudio);
        peakDetector_.Push(surface2D_);
    }

    std::vector<uint64_t>& Hashes(uint32_t peaksMultiplicator,
                                  const std::vector<PeakDescription>& peaksCollection,
                                  float groupingStep)
    {
        hashes_.clear();

        if (peaksCollection.size() > 0)
        {
            uint32_t maxChunkIndex;
            const auto& peaksMapped = GroupPeaks(peaksCollection, groupingStep, &maxChunkIndex);

            hashes_ = ConvertPeaksToHashes(peaksMultiplicator, peaksMapped, maxChunkIndex + 1);
        }

        return hashes_;
    }

    static std::vector<uint64_t> ConvertPeaksToHashes(uint32_t peaksMultiplicator,
                                                      const std::unordered_map<uint16_t, std::vector<uint16_t>>& peaksMapped,
                                                      size_t maxChunkIndex)
    {
        uint8_t lookaheadChunksCount = 1;

        uint32_t chunkIndexReduction = MusicSettings().SearchHistogrammIndexingStageReduction;

        auto hashChunksMapping = std::make_unique<uint32_t[]>(MusicSettings().LutHashCount);

        auto source = std::make_unique<std::vector<uint16_t>[]>(maxChunkIndex);

        for (const auto& bandPair : peaksMapped)
        {
            auto bandIndex = static_cast<uint64_t>(bandPair.first);
            const auto& bandOffsetVector = bandPair.second;

            uint32_t chunkIndex = 0;

            for (const auto peakOffset : bandOffsetVector)
            {
                chunkIndex += peakOffset;
                source[chunkIndex].push_back(bandIndex);
            }
        }

        std::vector<uint64_t> resultHashes;

        uint16_t lookaheadChunkPosition[lookaheadChunksCount];
        uint16_t lookaheadChunkSizeRw[lookaheadChunksCount];
        const uint16_t* lookaheadChunks[lookaheadChunksCount];

        const uint16_t* lookaheadChunkSize = static_cast<const uint16_t*>(lookaheadChunkSizeRw);

        for (uint32_t referenceChunkIndex = 0; referenceChunkIndex < maxChunkIndex; referenceChunkIndex++)
        {
            if (referenceChunkIndex + lookaheadChunksCount * 1.5 >= maxChunkIndex)
            {
                break;
            }

            const auto& referenceChunkVector = source[referenceChunkIndex];

            uint32_t totalLookaheadPeaks = 0;

            for (uint32_t n = 0; n < lookaheadChunksCount; n++)
            {
                const auto& lookaheadChunkVector = source[referenceChunkIndex + n + 1];
                lookaheadChunks[n] = lookaheadChunkVector.data();
                lookaheadChunkSizeRw[n] = lookaheadChunkVector.size();
                lookaheadChunkPosition[n] = 0;

                totalLookaheadPeaks += lookaheadChunkVector.size();
            }

            if (totalLookaheadPeaks < 2)
            {
                continue;
            }

            uint32_t referenceChunkIndexScaled = referenceChunkIndex / chunkIndexReduction;

            uint32_t lookaheadOffset = 0;

            for (uint16_t referenceBandIndex : referenceChunkVector)
            {
                const uint32_t referenceBandIndexShifted = static_cast<uint32_t>(referenceBandIndex) << 12;

                size_t peaksPerReferenceGenerated = 0;

                for (;; lookaheadOffset = (lookaheadOffset + 1) % lookaheadChunksCount)
                {
                    const auto* lookaheadChunkVector = lookaheadChunks[lookaheadOffset];
                    const uint16_t lookaheadPosition = lookaheadChunkPosition[lookaheadOffset];
                    const uint16_t lookaheadSize = lookaheadChunkSize[lookaheadOffset];

                    if (lookaheadSize < 1)
                    {
                        continue;
                    }

                    uint16_t lookaheadBandIndex = lookaheadChunkVector[lookaheadPosition];
                    lookaheadChunkPosition[lookaheadOffset] = (lookaheadPosition + 1) % lookaheadSize;

                    uint64_t hash = referenceBandIndexShifted;
                    hash |= lookaheadBandIndex << 2;
                    hash |= lookaheadOffset;

                    if (hashChunksMapping[hash] == 0 ||
                        hashChunksMapping[hash] != referenceChunkIndexScaled)
                    {
                        hashChunksMapping[hash] = referenceChunkIndexScaled;
                        resultHashes.push_back(hash << 32 | referenceChunkIndexScaled);
                    }

                    peaksPerReferenceGenerated++;

                    if (peaksPerReferenceGenerated >= peaksMultiplicator ||
                        peaksPerReferenceGenerated >= totalLookaheadPeaks)
                    {
                        break;
                    }
                }
            }
        }

        return resultHashes;
    }

    static size_t ConvertPeaksToPairBitmap(const MusicSettings settings,
                                           const std::unordered_map<uint16_t, std::vector<uint16_t>>& peaksMapped,
                                           size_t maxChunkIndex,
                                           uint8_t* hashBitmapIndex,
                                           uint32_t** hashBitmapStorage)
    {
        uint32_t hashesCount = 0;

        memset(hashBitmapIndex, 0, settings.LutHashCount);

        const int lookaheadChunksCount = 1;

        auto source = std::make_unique<std::vector<uint16_t>[]>(maxChunkIndex);

        for (const auto& bandPair : peaksMapped)
        {
            auto bandIndex = static_cast<uint64_t>(bandPair.first);
            const auto& bandOffsetVector = bandPair.second;

            uint32_t chunkIndex = 0;

            for (const auto peakOffset : bandOffsetVector)
            {
                chunkIndex += peakOffset;
                source[chunkIndex].push_back(bandIndex);
            }
        }

        uint16_t lookaheadChunkPosition[lookaheadChunksCount];
        uint16_t lookaheadChunkSizeRw[lookaheadChunksCount];
        const uint16_t* lookaheadChunks[lookaheadChunksCount];

        const uint16_t* lookaheadChunkSize = static_cast<const uint16_t*>(lookaheadChunkSizeRw);

        for (uint32_t referenceChunkIndex = 0; referenceChunkIndex < maxChunkIndex; referenceChunkIndex++)
        {
            if (referenceChunkIndex + lookaheadChunksCount * 1.5 >= maxChunkIndex)
            {
                break;
            }

            const auto& referenceChunkVector = source[referenceChunkIndex];

            uint32_t totalLookaheadPeaks = 0;

            for (uint32_t n = 0; n < lookaheadChunksCount; n++)
            {
                const auto& lookaheadChunkVector = source[referenceChunkIndex + n + 1];
                lookaheadChunks[n] = lookaheadChunkVector.data();
                lookaheadChunkSizeRw[n] = lookaheadChunkVector.size();
                lookaheadChunkPosition[n] = 0;

                totalLookaheadPeaks += lookaheadChunkVector.size();
            }

            if (totalLookaheadPeaks < settings.PeaksMultiplicator)
            {
                continue;
            }

            uint32_t referenceChunkIndexScaled = referenceChunkIndex;
            referenceChunkIndexScaled /= settings.SearchHistogrammIndexingStageReduction;

            uint32_t lookaheadOffset = 0;

            for (uint16_t referenceBandIndex : referenceChunkVector)
            {
                const uint32_t referenceBandIndexShifted = static_cast<uint32_t>(referenceBandIndex) << 12;

                size_t peaksPerReferenceGenerated = 0;

                for (;; lookaheadOffset = (lookaheadOffset + 1) % lookaheadChunksCount)
                {
                    const auto* lookaheadChunkVector = lookaheadChunks[lookaheadOffset];
                    const uint16_t lookaheadPosition = lookaheadChunkPosition[lookaheadOffset];
                    const uint16_t lookaheadSize = lookaheadChunkSize[lookaheadOffset];

                    if (lookaheadSize < 1)
                    {
                        continue;
                    }

                    uint16_t lookaheadBandIndex = lookaheadChunkVector[lookaheadPosition];
                    lookaheadChunkPosition[lookaheadOffset] = (lookaheadPosition + 1) % lookaheadSize;

                    uint64_t hash = referenceBandIndexShifted;
                    hash |= lookaheadBandIndex << 2;
                    hash |= lookaheadOffset;

                    auto hashBitmapIndexValue = hashBitmapIndex[hash];

                    if (hashBitmapIndexValue == 0)
                    {
                        hashBitmapStorage[hash][hashBitmapIndexValue] = referenceChunkIndexScaled;
                        hashBitmapIndex[hash] = referenceChunkIndexScaled > 0xffff ? 0x81 : 1;
                        hashesCount++;
                    }

                    peaksPerReferenceGenerated++;

                    if (peaksPerReferenceGenerated >= settings.PeaksMultiplicator)
                    {
                        break;
                    }
                }
            }
        }

        return hashesCount;
    }

    static const std::unordered_map<uint16_t, std::vector<uint16_t>> GroupPeaks(const std::vector<PeakDescription>& fragmentPeaks,
                                                                                float groupingStep,
                                                                                uint32_t* maxChunkIndex = nullptr)
    {
        if (maxChunkIndex != nullptr)
        {
            *maxChunkIndex = 0;
        }

        const size_t bandsCount = MusicSettings().FrequencyPoints;
        auto micBandsPrepare = std::make_unique<std::vector<uint32_t>[]>(bandsCount);

        std::unordered_map<uint16_t, std::vector<uint16_t>> micBands;

        for (float n = 0; n < fragmentPeaks.size(); n += groupingStep)
        {
            const auto& peakDescription = fragmentPeaks[static_cast<uint32_t>(n)];

            auto chunkIndex = peakDescription.ChunkIndex;

            micBandsPrepare[peakDescription.BandIndex].push_back(chunkIndex);

            if (micBands.find(peakDescription.BandIndex) == micBands.end())
            {
                micBands.emplace(peakDescription.BandIndex, std::vector<uint16_t>());
            }

            if (maxChunkIndex != nullptr && chunkIndex > *maxChunkIndex)
            {
                *maxChunkIndex = chunkIndex;
            }
        }

        for (size_t bandIndex = 0; bandIndex < bandsCount; bandIndex++)
        {
            const auto& sourceChunkVector = micBandsPrepare[bandIndex];

            if (sourceChunkVector.size() < 1)
            {
                continue;
            }

            auto& targetChunkVector = micBands[bandIndex];

            uint32_t previousIndex = 0;

            for (size_t n = 0; n < sourceChunkVector.size(); n++)
            {
                targetChunkVector.push_back(sourceChunkVector[n] - previousIndex);
                previousIndex = sourceChunkVector[n];
            }
        }

        return micBands;
    }
};
} // namespace dePhonica::MusicSearch
