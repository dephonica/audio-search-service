/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef SEARCHHASHESWORKER_H
#define SEARCHHASHESWORKER_H

#include <iostream>

#include <QThread>

#include "Interfaces/ICoreInstance.h"

namespace dePhonica::Core {

using namespace dePhonica::MusicSearch;
using namespace dePhonica::Core::Interfaces;

enum class SearchType
{
    PreSearch,
    Search
};

class SearchHashesWorker : public QThread
{
private:
    MusicSettings settings_;

    ICoreInstance& coreInstance_;
    std::function<void(const QString& message)> logFunction_;

    SearchType searchType_;

    std::vector<uint64_t> hashesToSearch_;

    std::unordered_map<uint16_t, std::vector<uint16_t>> fragmentPeaksGrouped_;
    std::vector<uint32_t> toTrackIndexes_;
    std::vector<LutResult> peaksCompareResult_;

    uint32_t** preSearchHistogramms_;
    uint32_t workerIndex_;
    uint32_t workersCount_;

public:
    SearchHashesWorker(ICoreInstance& coreInstance, std::function<void(const QString& message)> logFunction)
        : coreInstance_(coreInstance)
        , logFunction_(logFunction)
    {
    }

    ~SearchHashesWorker()
    {
        wait();
    }

    static std::vector<std::unique_ptr<SearchHashesWorker>> AllocateWorkers(size_t workersCount, ICoreInstance& coreInstance, std::function<void(const QString& message)> logFunction)
    {
        std::vector<std::unique_ptr<SearchHashesWorker>> workers;

        for (size_t n = 0; n < workersCount; n++)
        {
            workers.push_back(std::make_unique<SearchHashesWorker>(coreInstance, logFunction));
        }

        return workers;
    }

    static bool WaitAll(const std::vector<std::unique_ptr<SearchHashesWorker>>& workers)
    {
        while (true)
        {
            QThread::msleep(10);

            if (QThread::currentThread()->isInterruptionRequested())
            {
                for (const auto& worker : workers)
                {
                    worker->requestInterruption();
                }

                return false;
            } else
            {
                bool isAllDone = true;

                for (const auto& worker : workers)
                {
                    if (worker->isFinished() == false)
                    {
                        isAllDone = false;
                        break;
                    }
                }

                if (isAllDone)
                {
                    return true;
                }
            }
        }
    }

    static void CompareHashes(const std::vector<std::unique_ptr<SearchHashesWorker>>& workers, const std::vector<uint64_t>& fragmentHashes, uint32_t** preSearchHistogramms)
    {
        size_t hashCount = fragmentHashes.size();
        size_t workersCount = workers.size();
        size_t hashesPerWorker = hashCount / workersCount;

        size_t hashIndex = 0;

        std::vector<uint64_t> workerHashes;

        for (size_t n = 0; n < workersCount; n++)
        {
            workerHashes.clear();

            auto hashesToCopy = (n == (workersCount - 1)) ? hashCount - hashIndex : hashesPerWorker;

            for (size_t m = 0; m < hashesToCopy; m++)
            {
                workerHashes.push_back(fragmentHashes[hashIndex++]);
            }

            workers[n]->CompareHashes(n, workersCount, workerHashes, preSearchHistogramms);
        }
    }

    static void ComparePeaks(const std::vector<std::unique_ptr<SearchHashesWorker>>& workers,
                             const std::unordered_map<uint16_t, std::vector<uint16_t>>& fragmentPeaksGrouped,
                             const std::unique_ptr<uint8_t[]>& toTrackIndexes,
                             size_t tracksToCompareToCount,
                             size_t maxTrackCount)
    {
        size_t workersCount = workers.size();

        size_t tracksPerWorker = tracksToCompareToCount / workersCount;
        size_t toTrackIterator = 0;

        std::vector<uint32_t> workerTracks;
        workerTracks.reserve(tracksPerWorker * 2);

        for (size_t n = 0; n < workersCount; n++)
        {
            workerTracks.clear();

            while (true)
            {
                if ((n < (workersCount - 2) && workerTracks.size() >= tracksPerWorker) ||
                    toTrackIterator >= maxTrackCount)
                {
                    break;
                }

                if (toTrackIndexes[toTrackIterator])
                {
                    workerTracks.push_back(toTrackIterator);
                }

                toTrackIterator++;
            }

            workers[n]->ComparePeaks(fragmentPeaksGrouped, workerTracks);
        }
    }

    static void AggregateResultTracks(const std::vector<std::unique_ptr<SearchHashesWorker>>& workers,
                                      std::vector<LutResult>& resultTracks,
                                      bool isAscending)
    {
        for (const auto& worker : workers)
        {
            const auto& sourceResultTracks = worker->GetResultTracks();
            std::copy(sourceResultTracks.begin(), sourceResultTracks.end(), std::back_inserter(resultTracks));
        }

        if (isAscending)
        {
            std::sort(resultTracks.begin(), resultTracks.end(), [](const auto& trackOne, const auto& trackTwo) {
                return trackTwo.Catches > trackOne.Catches;
            });
        }
        else
        {
            std::sort(resultTracks.begin(), resultTracks.end(), [](const auto& trackOne, const auto& trackTwo) {
                return trackTwo.Catches < trackOne.Catches;
            });
        }
    }

    static size_t AggregatePreResult(ICoreInstance& coreInstance,
                                     uint32_t workersCount,
                                     uint32_t** preSearchHistogramms,
                                     size_t targetResultTracksCount,
                                     std::unique_ptr<uint8_t[]>& toTrackIndexes,
                                     std::function<void(const QString& message)> log)
    {
        uint32_t maxTrackIndex = coreInstance.AccessPeakStorage().GetMaxTrackIndex() + 1;

        log(QString("2.4 Aggregate entry. Max track index: %1. Building track rating histogramm").arg(maxTrackIndex));

        uint32_t maxTrackRating = 0;

        for (uint32_t trackIndex = 0; trackIndex < maxTrackIndex; trackIndex++)
        {
            uint32_t trackRating = 0;

            uint32_t* trackHistogramm = preSearchHistogramms[trackIndex];

            for (uint32_t worker = 0; worker < workersCount; worker++)
            {
                uint32_t maxWorkerValue = trackHistogramm[worker];

                if (maxWorkerValue > trackRating)
                {
                    trackRating = maxWorkerValue;
                }
            }

            trackHistogramm[0] = trackRating;

            if (trackRating > maxTrackRating)
            {
                maxTrackRating = trackRating;
            }
        }

        uint32_t trackRatingHistogramm[maxTrackRating + 1];
        memset(&trackRatingHistogramm, 0, (maxTrackRating + 1) * sizeof(uint32_t));

        for (size_t n = 0; n < maxTrackIndex; n++)
        {
            trackRatingHistogramm[preSearchHistogramms[n][0]]++;
        }

        log("2.5 Selecting minimal rating");

        size_t trackCount = 0;
        uint16_t minTrackRatingValue = 0;

        for (int n = maxTrackRating; n >= 0; n--)
        {
            trackCount += trackRatingHistogramm[n];

            if (trackCount >= targetResultTracksCount)
            {
                minTrackRatingValue = n;
                break;
            }
        }

        log(QString("2.6 Selecting tracks with minimal rating %1").arg(minTrackRatingValue));

        uint8_t* toTrackIndexesPointer = toTrackIndexes.get();

        size_t tracksCompareToCount = 0;

        for (size_t n = 0; n < maxTrackIndex; n++)
        {
            if (preSearchHistogramms[n][0] >= minTrackRatingValue)
            {
                toTrackIndexesPointer[n] = 1;
                tracksCompareToCount++;
            }
        }

        log("2.7 Aggregation done");

        return tracksCompareToCount;
    }

private:
    const std::vector<LutResult>& GetResultTracks() const { return peaksCompareResult_; }

    void ComparePeaks(const std::unordered_map<uint16_t, std::vector<uint16_t>>& fragmentPeaksGrouped,
                      const std::vector<uint32_t>& toTrackIndexes)
    {
        fragmentPeaksGrouped_ = fragmentPeaksGrouped;
        toTrackIndexes_ = toTrackIndexes;

        searchType_ = SearchType::Search;

        start();
    }

    void CompareHashes(uint32_t workerIndex, uint32_t workersCount, const std::vector<uint64_t>& fragmentHashes, uint32_t** preSearchHistogramms)
    {
        workerIndex_ = workerIndex;
        workersCount_ = workersCount;

        hashesToSearch_ = fragmentHashes;
        preSearchHistogramms_ = preSearchHistogramms;

        searchType_ = SearchType::PreSearch;

        start();
    }

    void run() override
    {
        if (searchType_ == SearchType::Search)
        {
            peaksCompareResult_ = coreInstance_.ComparePeaks(fragmentPeaksGrouped_, toTrackIndexes_);
        }
        else
        {
            coreInstance_.AccessInvertedIndex().Search(workerIndex_, workersCount_, hashesToSearch_, preSearchHistogramms_);
        }
    }
};

} // namespace dePhonica::Core

#endif // SEARCHHASHESWORKER_H
