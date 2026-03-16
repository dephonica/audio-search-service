/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef SESSIONMODEL_H
#define SESSIONMODEL_H

#include <math.h>
#include <stdio.h>

#include <queue>
#include <unordered_set>

#include <QAtomicInt>
#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QObject>
#include <QString>
#include <QThread>
#include <QWaitCondition>

#include "API/Session/SessionStatistics.h"
#include "Async/Primitives/ThreadSafeBool.h"
#include "Configuration.h"
#include "CoreException.h"
#include "CoreInstance.h"
#include "Engine/Fingerprinter.h"
#include "Engine/SearchHashesWorker.h"
#include "SessionFingerprintGenerator.h"

#define THREAD_TICK_MILLISECONDS 50
#define MAX_TRACKS_IN_RESULT 20
#define THREAD_INTERRUPTION_TIMEOUT_SECONDS 60

namespace dePhonica::Core::Api {

using namespace dePhonica::Core;
using namespace dePhonica::Buffers;
using namespace dePhonica::MusicSearch;

class SessionModel : public QThread
{
    Q_OBJECT

private:
    QMutex conditionLock_, processingLock_;
    QMutex requestQueueLock_, resultLock_;

    uint32_t searchWorkersCount_;

    ICoreInstance& coreInstance_;
    QJsonObject sessionInfo_;

    SingleBuffer<PCMTYPE> collectBuffer_;
    QWaitCondition isCollectBufferUpdated_;
    std::queue<uint32_t> requestLengthQueue_;

    enum class SampleTypes
    {
        none,
        f32le,
        s16le
    };

    SampleTypes sampleType_;

    std::vector<LutResult> searchResult_;
    QAtomicInt resultVersionIndex_, requestCountIndex_;
    float maxResultDelta_ = 0, sqAverageDelta_ = 0;

    ThreadSafeBool isProcessing_;
    QDateTime sessionStartupTime_, sessionActivityTime_;
    QAtomicInt sessionTotalSearchTime_, sessionPerSecondsSearchTime_, samplesHandled_;

    QMutex sessionLogLock_;
    QString sessionLog_;

    MusicSettings musicSettings_;

    std::unique_ptr<uint32_t[]> preSearchHistogrammsBuffer_;
    uint32_t** preSearchHistogramms_;

    SessionFingerprintGenerator fingerprintGenerator_;

    uint64_t threadId_ = 0;

    ThreadSafeBool isSessionFree_;
    QString sessionToken_;

    // Settings
    size_t maxTracksInResult_;

public:
    uint64_t GetThreadId() { return threadId_; }

    bool IsSessionFree() { return isSessionFree_.Value(); }
    void IsSessionFree(bool isFree) { isSessionFree_.Value(isFree); }

    QString GetSessionToken() { return sessionToken_; }
    void SetSessionToken(const QString& sessionToken) { sessionToken_ = sessionToken; }

    QDateTime GetSessionStartupTime() { QMutexLocker locker(&resultLock_); return sessionStartupTime_; }
    QDateTime GetSessionActivityTime() { QMutexLocker locker(&resultLock_); return sessionActivityTime_; }
    bool IsProcessing() { return isProcessing_.Value(); }

    SessionModel(ICoreInstance& coreInstance)
        : searchWorkersCount_(QThread::idealThreadCount())
        , coreInstance_(coreInstance)
        , collectBuffer_("SessionModel collection buffer", 16000 * 60)
        , sampleType_(SampleTypes::none)
        , resultVersionIndex_(0)
        , requestCountIndex_(0)
        , sessionStartupTime_(QDateTime::currentDateTime())
        , sessionTotalSearchTime_(0)
        , sessionPerSecondsSearchTime_(0)
        , samplesHandled_(0)
        , preSearchHistogrammsBuffer_(std::make_unique<uint32_t[]>(coreInstance.GetPreSearchHistogrammBufferSize()))
        , fingerprintGenerator_(musicSettings_, [this](const QString& message) { Log(message); })
        , isSessionFree_(true)
        , maxTracksInResult_(Configuration::instance().Get("maxTracksInResult", MAX_TRACKS_IN_RESULT))
    {
        Log(QString("*. preSearchHistogrammsBufferSize_ = %1").arg(coreInstance.GetPreSearchHistogrammBufferSize()));

        // Allocate pre-search histogramms
        preSearchHistogramms_ = new uint32_t*[coreInstance.AccessPeakStorage().GetMaxTrackIndex() + 1];

        if (preSearchHistogramms_ == nullptr)
        {
            throw CoreException("Unable to start session - not enough memory for pre-search index");
        }

        auto trackChunksCountArray = coreInstance.ModifyPeakStorage().GetTrackChunksCountArray();
        auto maxTrackIndex = coreInstance.AccessPeakStorage().GetMaxTrackIndex() + 1;

        uint32_t* chunkPointer = preSearchHistogrammsBuffer_.get();

        for (size_t trackIndex = 0; trackIndex < maxTrackIndex; trackIndex++)
        {
            preSearchHistogramms_[trackIndex] = chunkPointer;
            chunkPointer = chunkPointer + trackChunksCountArray[trackIndex] / musicSettings_.SearchHistogrammSearchStageReduction / 4 + 3 +
                           searchWorkersCount_;
        }

        if (chunkPointer > &preSearchHistogrammsBuffer_.get()[coreInstance.GetPreSearchHistogrammBufferSize()])
        {
            throw CoreException("Internal error while allocating histogramm buffers");
        }

        Log("Starting up session thread");
        start();
    }

    ~SessionModel()
    {
        Log(QString("Requesting session interruption for thread %1").arg(GetThreadId(), 0, 16));

        requestInterruption();
        wait();

        Log(QString("Session successfully interrupted for thread %1").arg(GetThreadId(), 0, 16));

        // Release pre-search histogramms
        delete[] preSearchHistogramms_;
    }

    void InitializeSession(const QJsonObject& sessionInfo)
    {
        QMutexLocker processingLocker(&processingLock_);

        {
            QMutexLocker sessionLogLocker(&sessionLogLock_);
            coreInstance_.DumpSessionData(collectBuffer_, sessionLog_, sessionInfo_.contains("storeSessionData"));
        }

        Flush();

        QMutexLocker resultLocker(&resultLock_);

        resultVersionIndex_ = 0;
        requestCountIndex_ = 0;
        maxResultDelta_ = 0;
        sqAverageDelta_ = 0;

        sessionStartupTime_ = QDateTime::currentDateTime();
        sessionActivityTime_ = QDateTime::currentDateTime();

        sessionTotalSearchTime_ = 0;
        sessionPerSecondsSearchTime_ = 0;
        samplesHandled_ = 0;

        searchResult_.clear();

        // Process session settings
        sessionInfo_ = sessionInfo;

        if (sessionInfo.contains("sampleType") == false)
        {
            throw CoreException("Undefined 'sampleType' property in the session definition. Valid values are: 'f32le', 's16le'");
        }

        auto sampleType = sessionInfo["sampleType"].toString();
        if (sampleType == "f32le")
        {
            sampleType_ = SampleTypes::f32le;
        }
        else if (sampleType == "s16le")
        {
            sampleType_ = SampleTypes::s16le;
        }

        memset(preSearchHistogrammsBuffer_.get(), 0, coreInstance_.GetPreSearchHistogrammBufferSize());

        fingerprintGenerator_.Cleanup();

        QThread::msleep(THREAD_TICK_MILLISECONDS);
    }

    void Flush()
    {
        QMutexLocker locker(&requestQueueLock_);

        collectBuffer_.DataLengthSamples(0);

        while (requestLengthQueue_.empty() == false)
        {
            requestLengthQueue_.pop();
        }
    }

    SessionStatistics GetSessionStatistics()
    {
        SessionStatistics sessionStatistics;
        sessionStatistics.TotalSessionTime = sessionTotalSearchTime_;
        sessionStatistics.SearchTimePerSecond = sessionPerSecondsSearchTime_;

        return sessionStatistics;
    }

    QJsonObject GetInformation(const bool isBlocking)
    {
        Log(QString("Request information at thread %1").arg(GetThreadId(), 0, 16));

        while (isBlocking && isInterruptionRequested() == false)
        {
            if (resultVersionIndex_ >= requestCountIndex_)
            {
                Log(QString("Unlocking Get Session Information at thread %1 due to processing finished").arg(GetThreadId(), 0, 16));
                break;
            }

            QThread::msleep(THREAD_TICK_MILLISECONDS);
        }

        QMutexLocker locker(&resultLock_);
        sessionActivityTime_ = QDateTime::currentDateTime();

        auto sessionTotalSearchTime = static_cast<int>(sessionTotalSearchTime_);
        auto sessionPerSecondsSearchTime = static_cast<int>(sessionPerSecondsSearchTime_);

        auto maxResultDelta = maxResultDelta_;
        auto sqAverageDelta = sqAverageDelta_;

        QJsonArray tracksObject;
        for (auto& result : searchResult_)
        {
            tracksObject.append(QJsonObject(
                { { "fileIndex", static_cast<int>(result.TrackIndex) },
                  { "fileName", coreInstance_.GetFileNameByIndex(result.TrackIndex) },
                  { "filePositionSeconds",
                    static_cast<double>(result.ChunkIndex * (musicSettings_.SliceDurationSeconds - musicSettings_.SliceOverlapSeconds)) },
                  { "similarity", static_cast<int>(result.Catches) } }));
        }

        Log(QString("Return information at thread %1").arg(GetThreadId(), 0, 16));

        return { { "resultVersion", static_cast<int>(resultVersionIndex_) },
                 { "resultTracks", tracksObject },
                 { "maxResultDelta", maxResultDelta },
                 { "squareAverageDelta", sqAverageDelta },
                 { "sessionSearchTimeMilliseconds", static_cast<int>(sessionTotalSearchTime) },
                 { "averateSearchTimePerSecond", static_cast<int>(sessionPerSecondsSearchTime) },
                 { "result", "ok" } };
    }

    QJsonObject PushSamples(const QByteArray& samples)
    {
        std::vector<PCMTYPE> samplesVector;

        if (sampleType_ == SampleTypes::f32le)
        {
            auto samplesCount = samples.size() / sizeof(float);
            auto samplesFloat = reinterpret_cast<const float*>(samples.data());
            std::copy(samplesFloat, samplesFloat + samplesCount, std::back_inserter(samplesVector));
        }
        else if (sampleType_ == SampleTypes::s16le)
        {
            auto samplesCount = samples.size() / sizeof(short);
            auto samplesShort = reinterpret_cast<const short*>(samples.data());

            for (size_t n = 0; n < samplesCount; n++)
            {
                samplesVector.push_back(static_cast<float>(samplesShort[n]) / 32768.0f);
            }
        }
        else
        {
            throw CoreException("Unable to push samples into the session with an invalid session info");
        }

        int samplesToPush = static_cast<int>(musicSettings_.MaxSearchFragmentLengthSeconds * musicSettings_.TargetSampleRate) -
                            (collectBuffer_.DataLengthSamples() + samplesVector.size());

        if (samplesToPush > 0)
        {
            samplesToPush = std::min(static_cast<size_t>(samplesToPush), samplesVector.size());

            collectBuffer_.Ensure(collectBuffer_.DataLengthSamples() + samplesToPush);
            std::copy(samplesVector.begin(),
                      samplesVector.begin() + samplesToPush,
                      collectBuffer_.BufferData().begin() + collectBuffer_.DataLengthSamples());
            collectBuffer_.DataLengthSamples(collectBuffer_.DataLengthSamples() + samplesToPush);

            {
                QMutexLocker locker(&requestQueueLock_);
                requestLengthQueue_.push(collectBuffer_.DataLengthSamples());
                sessionActivityTime_ = QDateTime::currentDateTime();
            }

            conditionLock_.lock();
            isCollectBufferUpdated_.wakeAll();
            conditionLock_.unlock();

            requestCountIndex_++;
        }
        else
        {
            samplesToPush = 0;
        }

        return { { "samplesPushed", static_cast<int>(samplesVector.size()) },
                 { "samplesCollected", static_cast<int>(collectBuffer_.DataLengthSamples()) },
                 { "result", "ok" } };
    }

protected:
    void run()
    {
        threadId_ = reinterpret_cast<uint64_t>(QThread::currentThreadId());

        qInfo().noquote() << QString("Thread started with ID: %1").arg(threadId_, 0, 16);
        Log(QString("0. Search threads in use: %1").arg(searchWorkersCount_));

        Fingerprinter fingerprinter(musicSettings_);

        size_t maxTrackIndex = coreInstance_.AccessPeakStorage().GetMaxTrackIndex() + 1;
        auto tracksCompareTo = std::make_unique<uint8_t[]>(maxTrackIndex);

        auto workers = SearchHashesWorker::AllocateWorkers(searchWorkersCount_, coreInstance_, [this](const QString& message) {
            Log(message);
        });

        while (isInterruptionRequested() == false)
        {
            conditionLock_.lock();
            bool isBufferUpdated = isCollectBufferUpdated_.wait(&conditionLock_, THREAD_TICK_MILLISECONDS);
            conditionLock_.unlock();

            if (isBufferUpdated == false)
            {
                continue;
            }

            while (true)
            {
                uint32_t requestLength = 0;

                {
                    QMutexLocker locker(&requestQueueLock_);

                    if (requestLengthQueue_.size() == 0)
                    {
                        break;
                    }

                    requestLength = requestLengthQueue_.front();
                    requestLengthQueue_.pop();

                    samplesHandled_ = requestLength;
                    sessionActivityTime_ = QDateTime::currentDateTime();
                }

                if (requestLength < musicSettings_.TargetSampleRate * 2)
                {
                    resultVersionIndex_++;
                    continue; // Skip fragment processing until will be collected 2 seconds.
                }

                auto iterationStartDateTime = QDateTime::currentDateTime();

                try
                {
                    isProcessing_.Set();
                    QMutexLocker processingLocker(&processingLock_);

                    SingleBuffer<float> croppedBuffer("Session model crop buffer");
                    croppedBuffer.Copy(collectBuffer_.BufferData().data(), requestLength, musicSettings_.TargetSampleRate);
                    croppedBuffer.DataLengthSamples(requestLength);

                    Log(QString("1. Generating fingerprint for fragment %1 ms")
                            .arg(requestLength * 1000 / musicSettings_.TargetSampleRate));

                    auto fragmentPeaks = fingerprintGenerator_.GenerateFingerprint(croppedBuffer);

                    std::vector<LutResult> searchResult;
                    searchResult.reserve(maxTrackIndex);

                    Log(QString("3. Pre-search hashes"));

                    auto preSearchHashes = fingerprinter.Hashes(9, fragmentPeaks, 1);

                    Log(QString("3.1. Pre-search fragment of %1 hashes").arg(preSearchHashes.size()));
                    SearchHashesWorker::CompareHashes(workers, preSearchHashes, preSearchHistogramms_);

                    Log(QString("3.2. Pre-search fragment wait"));
                    if (SearchHashesWorker::WaitAll(workers) == false) // FALSE == termination requested
                    {
                        break;
                    }

                    Log(QString("3.3. Pre-search fragment aggregate"));

                    if (requestLength < musicSettings_.TargetSampleRate * 3)
                    {
                        QMutexLocker locker(&resultLock_);
                        resultVersionIndex_++;
                        sessionActivityTime_ = QDateTime::currentDateTime();

                        isProcessing_.Reset();

                        continue; // Skip second stage processing until will be collected 3 seconds.
                    }

                    auto tracksCompareToCount = SearchHashesWorker::AggregatePreResult(coreInstance_,
                                                                                       workers.size(),
                                                                                       preSearchHistogramms_,
                                                                                       maxTrackIndex / 50,
                                                                                       tracksCompareTo,
                                                                                       [this](const QString& message) { Log(message); });

                    float maxDelta = 1.0f;
                    float sqAverageDelta = 0;

                    searchResult.clear();

                    Log(QString("4.2. Tracks to compare to: %1, peaks to compare: %2").arg(tracksCompareToCount).arg(fragmentPeaks.size()));

                    auto fragmentPeaksGrouped = Fingerprinter::GroupPeaks(fragmentPeaks, 2);

                    SearchHashesWorker::ComparePeaks(workers, fragmentPeaksGrouped, tracksCompareTo, tracksCompareToCount, maxTrackIndex);
                    if (SearchHashesWorker::WaitAll(workers) == false) // FALSE == termination requested
                    {
                        break;
                    }

                    SearchHashesWorker::AggregateResultTracks(workers, searchResult, false);

                    Log("5. Calculate approximation.");
                    maxDelta = EstimateApprox(searchResult, sqAverageDelta);

                    Log(QString("6. Max delta: %1").arg(maxDelta));
                    Log("7. Assigning result...");

                    {
                        QMutexLocker locker(&resultLock_);

                        sessionActivityTime_ = QDateTime::currentDateTime();

                        searchResult_.clear();
                        for (size_t n = 0; n < searchResult.size() && n < maxTracksInResult_; n++)
                        {
                            searchResult_.push_back(searchResult[n]);
                        }

                        maxResultDelta_ = maxDelta;
                        sqAverageDelta_ = sqAverageDelta;

                        resultVersionIndex_++;
                    }

                    Log("8. Done...");
                }
                catch (MusicException& ex)
                {
                    qInfo() << QString("Exception in search thread: ") + ex.what();
                }

                if (searchResult_.size() > 0)
                {
                    Log("9. Top track: " + coreInstance_.GetFileNameByIndex(searchResult_[0].TrackIndex));
                    Log(QString("10. Track rating: %1").arg(preSearchHistogramms_[searchResult_[0].TrackIndex][0]));
                }

                auto iterationTimeMilliseconds = iterationStartDateTime.msecsTo(QDateTime::currentDateTime());
                sessionTotalSearchTime_ += iterationTimeMilliseconds;
                sessionPerSecondsSearchTime_ = sessionTotalSearchTime_ /
                                               (static_cast<double>(samplesHandled_) / musicSettings_.TargetSampleRate);

                isProcessing_.Reset();
            }
        }

        isProcessing_.Reset();

        qInfo() << "Thread finished with ID: " << QThread::currentThreadId();
    }

private:
    QDateTime lastLogTimestamp_;

    void Log(QString message)
    {
        auto now = QDateTime::currentDateTime();

        if (lastLogTimestamp_.isNull())
        {
            lastLogTimestamp_ = now;
        }

        auto diffMilliseconds = lastLogTimestamp_.msecsTo(now);

        lastLogTimestamp_ = now;

        auto console = qDebug();
        console.nospace();
        console.noquote();

        auto logLine = QString("[%1 +%2 msec] (%3) - %4")
                           .arg(now.toString())
                           .arg(diffMilliseconds)
                           .arg((size_t)QThread::currentThreadId(), 0, 16)
                           .arg(message);

        console << logLine;

        QMutexLocker sessionLogLocker(&sessionLogLock_);
        sessionLog_ += logLine + "\n";
    }

    void Approximate(const std::vector<LutResult>& y, float& a, float& b)
    {
        double sumX = 0;
        double sumY = 0;
        double sumX2 = 0;
        double sumXY = 0;

        size_t n = y.size();

        for (size_t i = 0; i < n; i++)
        {
            sumX += i;
            sumY += y[i].Catches;
            sumX2 += i * i;
            sumXY += i * y[i].Catches;
        }

        a = (n * sumXY - (sumX * sumY)) / (n * sumX2 - sumX * sumX);
        b = (sumY - a * sumX) / n;
    }

    float EstimateApprox(const std::vector<LutResult>& y, float& sqAverageDelta)
    {
        if (y.size() == 0)
        {
            sqAverageDelta = 0;
            return 0;
        }

        float a, b;
        Approximate(y, a, b);

        double delta = 0;
        double maxDelta = 0;

        for (size_t i = 0; i < y.size(); i++)
        {
            double yc = a * i + b;
            double diff = y[i].Catches / yc;
            delta += diff * diff;

            if (diff > maxDelta)
            {
                maxDelta = diff;
            }
        }

        sqAverageDelta = std::sqrt(delta / y.size());

        return maxDelta;
    }
};

} // namespace dePhonica::Core::Api

#endif // SESSIONMODEL_H
