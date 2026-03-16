/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef PEAKCOMPAREWORKER_H
#define PEAKCOMPAREWORKER_H

#include "Engine/PeakStorage.h"
#include "Interfaces/ICoreInstance.h"

#include "Async/Primitives/ThreadSafeLong.h"

namespace dePhonica::Core {

using namespace dePhonica::MusicSearch;
using namespace dePhonica::Core::Interfaces;

class PeakCompareWorker
{
private:
    MusicSettings settings_;
    PeakStorage& peakStorage_;

public:
    PeakCompareWorker(PeakStorage& peakStorage)
        : peakStorage_(peakStorage)
    {
    }

    const std::vector<LutResult> Compare(const std::unordered_map<uint16_t, std::vector<uint16_t>>& fragmentPeaksGrouped,
                                         const std::vector<uint32_t>& toTrackIndexes) const
    {
        std::vector<LutResult> results;
        results.reserve(toTrackIndexes.size());

        for (auto trackIndex : toTrackIndexes)
        {
            results.push_back(Compare(fragmentPeaksGrouped, trackIndex));
        }

        return results;
    }

    const LutResult Compare(const std::unordered_map<uint16_t, std::vector<uint16_t>>& fragmentPeaksGrouped, uint32_t toTrackIndex) const
    {
        const auto* trackBands = peakStorage_.GetTrackPeaks(toTrackIndex);

        uint32_t sourceChunks = peakStorage_.GetTrackChunksCount(toTrackIndex);

        uint32_t maxFragmentChunkIndex = settings_.MaxFragmentChunkIndex;

        uint32_t offsetHistogramm[maxFragmentChunkIndex + sourceChunks];
        memset(&offsetHistogramm, 0, sizeof(offsetHistogramm));

        uint16_t bandsRemaining = fragmentPeaksGrouped.size();

        auto fragmentBandIterator = fragmentPeaksGrouped.begin();

        LutResult result;
        result.TrackIndex = 0;
        result.ChunkIndex = 0;
        result.Catches = 0;

        while (bandsRemaining > 0)
        {
            if (QThread::currentThread()->isInterruptionRequested())
            {
                return result;
            }

            const auto& micBandPair = *fragmentBandIterator;
            fragmentBandIterator++;
            bandsRemaining--;

            uint16_t sourceBandIndex = micBandPair.first;

            const auto* trackBandChunks = trackBands[sourceBandIndex];

            if (trackBandChunks == NULL)
            {
                continue;
            }

            uint32_t trackBandLength = *reinterpret_cast<const uint32_t*>(trackBandChunks);
            trackBandChunks = trackBandChunks + 2;

            auto bandItemsData = micBandPair.second.data();
            size_t bandItemsCount = micBandPair.second.size();

            if (bandItemsCount == 1)
            {
                ProcessBandOnePeak(bandItemsData[0], trackBandChunks, trackBandLength, maxFragmentChunkIndex, offsetHistogramm);
            }
            else if (bandItemsCount == 2)
            {
                ProcessBandTwoPeaks(bandItemsData[0],
                                    bandItemsData[0] + bandItemsData[1],
                                    trackBandChunks,
                                    trackBandLength,
                                    maxFragmentChunkIndex,
                                    offsetHistogramm);
            }
            else if (bandItemsCount == 3)
            {
                ProcessBandThreePeaks(bandItemsData[0],
                                      bandItemsData[0] + bandItemsData[1],
                                      bandItemsData[0] + bandItemsData[1] + bandItemsData[2],
                                      trackBandChunks,
                                      trackBandLength,
                                      maxFragmentChunkIndex,
                                      offsetHistogramm);
            }
            else if (bandItemsCount == 4)
            {
                ProcessBandFourPeaks(bandItemsData[0],
                                     bandItemsData[0] + bandItemsData[1],
                                     bandItemsData[0] + bandItemsData[1] + bandItemsData[2],
                                     bandItemsData[0] + bandItemsData[1] + bandItemsData[2] + bandItemsData[3],
                                     trackBandChunks,
                                     trackBandLength,
                                     maxFragmentChunkIndex,
                                     offsetHistogramm);
            }
            else
            {
                ProcessBandLotPeaks(
                    bandItemsData, bandItemsCount, trackBandChunks, trackBandLength, maxFragmentChunkIndex, offsetHistogramm);
            }
        }

        uint32_t maxValue = 0;
        uint32_t maxOffset = 0;

        for (size_t n = maxFragmentChunkIndex; n < sourceChunks + maxFragmentChunkIndex; n++)
        {
            if (offsetHistogramm[n] > maxValue)
            {
                maxValue = offsetHistogramm[n];
                maxOffset = n;
            }
        }

        result.TrackIndex = toTrackIndex;
        result.ChunkIndex = maxOffset - maxFragmentChunkIndex;
        result.Catches = maxValue;

        return result;
    }

    inline void ProcessBandOnePeak(uint16_t micPeakIndexOne,
                                   const uint16_t* trackBandChunks,
                                   uint32_t trackBandLength,
                                   uint32_t maxFragmentChunkIndex,
                                   uint32_t* offsetHistogramm) const __attribute__((always_inline))
    {
        const uint64_t* trackChunkPointer = reinterpret_cast<const uint64_t*>(&trackBandChunks[0]);

        uint32_t trackPeakIndex = maxFragmentChunkIndex - micPeakIndexOne;

        for (size_t n = 0; n < trackBandLength / 4; n++)
        {
            uint64_t quadroChunk = *trackChunkPointer;
            trackChunkPointer = trackChunkPointer + 1;

            trackPeakIndex += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndex]++;
            quadroChunk >>= 16;

            trackPeakIndex += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndex]++;
            quadroChunk >>= 16;

            trackPeakIndex += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndex]++;
            quadroChunk >>= 16;

            trackPeakIndex += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndex]++;
        }
    }

    inline void ProcessBandTwoPeaks(uint16_t micPeakIndexOne,
                                    uint16_t micPeakIndexTwo,
                                    const uint16_t* trackBandChunks,
                                    uint32_t trackBandLength,
                                    uint32_t maxFragmentChunkIndex,
                                    uint32_t* offsetHistogramm) const __attribute__((always_inline))
    {
        const uint64_t* trackChunkPointer = reinterpret_cast<const uint64_t*>(&trackBandChunks[0]);

        uint32_t trackPeakIndexOne = maxFragmentChunkIndex - micPeakIndexOne;
        uint32_t trackPeakIndexTwo = maxFragmentChunkIndex - micPeakIndexTwo;

        for (size_t n = 0; n < trackBandLength / 4; n++)
        {
            uint64_t quadroChunk = *trackChunkPointer;
            trackChunkPointer = trackChunkPointer + 1;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
        }
    }

    inline void ProcessBandThreePeaks(uint16_t micPeakIndexOne,
                                      uint16_t micPeakIndexTwo,
                                      uint16_t micPeakIndexThree,
                                      const uint16_t* trackBandChunks,
                                      uint32_t trackBandLength,
                                      uint32_t maxFragmentChunkIndex,
                                      uint32_t* offsetHistogramm) const __attribute__((always_inline))
    {
        const uint64_t* trackChunkPointer = reinterpret_cast<const uint64_t*>(&trackBandChunks[0]);

        uint32_t trackPeakIndexOne = maxFragmentChunkIndex - micPeakIndexOne;
        uint32_t trackPeakIndexTwo = maxFragmentChunkIndex - micPeakIndexTwo;
        uint32_t trackPeakIndexThree = maxFragmentChunkIndex - micPeakIndexThree;

        for (size_t n = 0; n < trackBandLength / 4; n++)
        {
            uint64_t quadroChunk = *trackChunkPointer;
            trackChunkPointer = trackChunkPointer + 1;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
        }
    }

    inline void ProcessBandFourPeaks(uint16_t micPeakIndexOne,
                                     uint16_t micPeakIndexTwo,
                                     uint16_t micPeakIndexThree,
                                     uint16_t micPeakIndexFour,
                                     const uint16_t* trackBandChunks,
                                     uint32_t trackBandLength,
                                     uint32_t maxFragmentChunkIndex,
                                     uint32_t* offsetHistogramm) const __attribute__((always_inline))
    {
        const uint64_t* trackChunkPointer = reinterpret_cast<const uint64_t*>(&trackBandChunks[0]);

        uint32_t trackPeakIndexOne = maxFragmentChunkIndex - micPeakIndexOne;
        uint32_t trackPeakIndexTwo = maxFragmentChunkIndex - micPeakIndexTwo;
        uint32_t trackPeakIndexThree = maxFragmentChunkIndex - micPeakIndexThree;
        uint32_t trackPeakIndexFour = maxFragmentChunkIndex - micPeakIndexFour;

        for (size_t n = 0; n < trackBandLength / 4; n++)
        {
            uint64_t quadroChunk = *trackChunkPointer;
            trackChunkPointer = trackChunkPointer + 1;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexFour += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            offsetHistogramm[trackPeakIndexFour]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexFour += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            offsetHistogramm[trackPeakIndexFour]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexFour += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            offsetHistogramm[trackPeakIndexFour]++;
            quadroChunk >>= 16;

            trackPeakIndexOne += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexTwo += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexThree += static_cast<uint16_t>(quadroChunk);
            trackPeakIndexFour += static_cast<uint16_t>(quadroChunk);
            offsetHistogramm[trackPeakIndexOne]++;
            offsetHistogramm[trackPeakIndexTwo]++;
            offsetHistogramm[trackPeakIndexThree]++;
            offsetHistogramm[trackPeakIndexFour]++;
        }
    }

    inline void ProcessBandLotPeaks(const uint16_t* fragmentBandChunks,
                                    uint32_t fragmentBandLength,
                                    const uint16_t* trackBandChunks,
                                    uint32_t trackBandLength,
                                    uint32_t maxFragmentChunkIndex,
                                    uint32_t* offsetHistogramm) const __attribute__((always_inline))
    {
        int32_t micPeakIndex = 0;

        for (uint32_t i = 0; i < fragmentBandLength; i++)
        {
            micPeakIndex += *fragmentBandChunks;
            fragmentBandChunks = fragmentBandChunks + 1;

            const uint64_t* trackChunkPointer = reinterpret_cast<const uint64_t*>(&trackBandChunks[0]);

            uint32_t trackPeakIndex = maxFragmentChunkIndex - micPeakIndex;

            for (size_t n = 0; n < trackBandLength / 4; n++)
            {
                uint64_t quadroChunk = *trackChunkPointer;
                trackChunkPointer = trackChunkPointer + 1;

                trackPeakIndex += static_cast<uint16_t>(quadroChunk);
                offsetHistogramm[trackPeakIndex]++;
                quadroChunk >>= 16;

                trackPeakIndex += static_cast<uint16_t>(quadroChunk);
                offsetHistogramm[trackPeakIndex]++;
                quadroChunk >>= 16;

                trackPeakIndex += static_cast<uint16_t>(quadroChunk);
                offsetHistogramm[trackPeakIndex]++;
                quadroChunk >>= 16;

                trackPeakIndex += static_cast<uint16_t>(quadroChunk);
                offsetHistogramm[trackPeakIndex]++;
            }
        }
    }
};

} // namespace dePhonica::Core

#endif // PEAKCOMPAREWORKER_H
