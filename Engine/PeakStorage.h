/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef PEAKSTORAGE_H
#define PEAKSTORAGE_H

#include <string.h>

#include <iostream>
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>

#include <QDateTime>
#include <QMutex>
#include <QMutexLocker>

#include "Async/Primitives/ThreadSafeLong.h"
#include "LutSourceInfo.h"
#include "MusicSettings.h"
#include "PeakDescription.h"

namespace dePhonica::MusicSearch {

using namespace dePhonica::Async::Primitives;

class PeakStorage
{
private:
    QMutex lock_;

    const MusicSettings& settings_;

    std::map<uint32_t, uint16_t**> peakStorageWrite_;
    std::map<uint32_t, size_t> trackChunksCountWrite_;

    uint16_t*** peakStorageRead_;
    size_t* trackChunksCountRead_;

    ThreadSafeLong maxTrackChunks_, maxTrackIndex_, trackCount_, totalChunkCount_;

    QMutex lastModificationLock_;
    QDateTime lastModificationTimestamp_;

public:
    PeakStorage(const MusicSettings& settings)
        : settings_(settings)
        , peakStorageRead_(nullptr)
        , trackChunksCountRead_(nullptr)
        , maxTrackChunks_(0)
        , maxTrackIndex_(0)
    {
    }

    ~PeakStorage()
    {
        for (auto& trackPeaks : peakStorageWrite_)
        {
            const auto* bandsArray = trackPeaks.second;

            for (size_t n = 0; n < settings_.FrequencyPoints; n++)
            {
                if (bandsArray[n] != NULL)
                {
                    delete[] bandsArray[n];
                    break;
                }
            }
        }
    }

    QDateTime GetLastModificationTimestamp()
    {
        QMutexLocker lock(&lastModificationLock_);
        return lastModificationTimestamp_;
    }

    void StoreTrackPeaks(uint32_t trackIndex,
                         const std::unordered_map<uint16_t, std::vector<uint16_t>>& peakBuffer,
                         uint32_t totalPeaksCount,
                         uint32_t maxChunkIndex)
    {
        UpdateLastModificationTimestamp();

        auto chunksBuffer = new uint16_t[totalPeaksCount + settings_.FrequencyPoints * 2];

        {
            auto** trackMap = new uint16_t*[settings_.FrequencyPoints];
            memset(trackMap, 0, sizeof(uint16_t*) * settings_.FrequencyPoints);

            size_t chunkBufferPointer = 0;

            for (auto& bandPair : peakBuffer)
            {
                auto& bandSourceVector = bandPair.second;
                size_t bandSourceVectorSize = bandSourceVector.size();
                auto* bandTargetVector = trackMap[bandPair.first] = &chunksBuffer[chunkBufferPointer];

                chunkBufferPointer += bandSourceVectorSize + 2;

                uint32_t* bandTargetVectorSizePointer = reinterpret_cast<uint32_t*>(bandTargetVector);
                *bandTargetVectorSizePointer = bandSourceVectorSize;

                bandTargetVector = bandTargetVector + 2;

                for (size_t n = 0; n < bandPair.second.size(); n++)
                {
                    bandTargetVector[n] = bandSourceVector[n];
                }
            }

            // Synchronized section
            lock_.lock();

            peakStorageWrite_[trackIndex] = trackMap;
            trackChunksCountWrite_[trackIndex] = maxChunkIndex;

            trackCount_ = trackChunksCountWrite_.size();

            lock_.unlock();
            // Synchronized section

            if (maxChunkIndex > maxTrackChunks_)
            {
                maxTrackChunks_ = maxChunkIndex;
            }

            if (trackIndex > maxTrackIndex_)
            {
                maxTrackIndex_ = trackIndex;
            }
        }
    }

    void RemoveTrackPeaks(int trackIndex)
    {
        UpdateLastModificationTimestamp();

        QMutexLocker lock(&lock_);

        uint16_t** trackBands = peakStorageWrite_[trackIndex];

        for (size_t n = 0; n < settings_.FrequencyPoints; n++)
        {
            if (trackBands[n] != nullptr)
            {
                uint16_t* memoryChunkStart = trackBands[n];
                delete[] memoryChunkStart;
                break;
            }
        }

        peakStorageWrite_.erase(trackIndex);
        trackChunksCountWrite_.erase(trackIndex);

        trackCount_ = trackChunksCountWrite_.size();
    }

    bool IsFinalized()
    {
        QMutexLocker lock(&lock_);
        return trackChunksCountRead_ != nullptr;
    }

    void Finalize()
    {
        std::cout << "Finalizing track index storage... ";

        {
            QMutexLocker lock(&lastModificationLock_);
            lastModificationTimestamp_ = QDateTime();
        }

        // Synchronized section
        // Lock here to prevent write storage being updated while finalizing
        QMutexLocker lock(&lock_);

        auto maxTrackIndex = GetMaxTrackIndex() + 1;

        auto peakStorageRead = new uint16_t**[maxTrackIndex];
        auto trackChunksCountRead = new size_t[maxTrackIndex];

        memset(peakStorageRead, 0, maxTrackIndex * sizeof(uint16_t**));
        memset(trackChunksCountRead, 0, maxTrackIndex * sizeof(size_t));

        for (auto& trackStoragePair : peakStorageWrite_)
        {
            peakStorageRead[trackStoragePair.first] = trackStoragePair.second;
            trackChunksCountRead[trackStoragePair.first] = trackChunksCountWrite_[trackStoragePair.first];

            totalChunkCount_ += trackChunksCountWrite_[trackStoragePair.first];
        }

        if (peakStorageRead_ != nullptr)
        {
            delete[] peakStorageRead_;
        }

        if (trackChunksCountRead_ != nullptr)
        {
            delete[] trackChunksCountRead_;
        }

        peakStorageRead_ = peakStorageRead;
        trackChunksCountRead_ = trackChunksCountRead;

        std::cout << "done" << std::endl;
    }

    uint16_t** GetTrackPeaks(uint32_t trackIndex)
    {
        QMutexLocker locker(&lock_);
        return peakStorageRead_[trackIndex];
    }

    size_t GetTrackChunksCount(uint32_t trackIndex)
    {
        QMutexLocker locker(&lock_);
        return trackChunksCountRead_[trackIndex];
    }

    const std::unique_ptr<size_t[]> GetTrackChunksCountArray()
    {
        QMutexLocker locker(&lock_);

        auto tracksCount = GetMaxTrackIndex() + 1;
        auto resultArray = std::make_unique<size_t[]>(tracksCount);
        memcpy(resultArray.get(), trackChunksCountRead_, tracksCount * sizeof(size_t));

        return resultArray;
    }

    size_t GetMaxTrackChunks() const { return maxTrackChunks_.Value(); }
    size_t GetMaxTrackIndex() const { return maxTrackIndex_.Value(); }

    size_t GetTracksCount() const { return trackCount_.Value(); }
    size_t GetTotalChunkCount() const { return totalChunkCount_.Value(); }

private:
    void UpdateLastModificationTimestamp()
    {
        QMutexLocker lock(&lastModificationLock_);
        lastModificationTimestamp_ = QDateTime::currentDateTime();
    }
};

} // namespace dePhonica::MusicSearch

#endif // PEAKSTORAGE_H
