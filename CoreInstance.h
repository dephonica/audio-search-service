/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef COREINSTANCE_H
#define COREINSTANCE_H

#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <sys/mman.h>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMutex>

#include "CoreException.h"
#include "Engine/InvertedIndex.h"
#include "Engine/PeakCompareWorker.h"
#include "Engine/PeakStorage.h"
#include "FingerprintEnumerator.h"
#include "HotloadWatchdog.h"
#include "Interfaces/ICoreInstance.h"
#include "LutLoader.h"

#define FINGERPRINT_LOAD_TIMEOUT_MILLISECONDS 20000

namespace dePhonica::Core {

using namespace dePhonica::Core::Interfaces;
using namespace dePhonica::MusicSearch;

class CoreInstance : public ICoreInstance
{
private:
    QMutex lock_;

    MusicSettings settings_;

    const QString fingerprintSearchPath_;
    const QString hashSearchPath_;

    FingerprintEnumerator fingerprintEnumerator_;

    PeakStorage peakStorage_;
    PeakCompareWorker peakComparer_;

    InvertedIndex invertedIndex_;

    bool forceSessionDataStored_;
    QString sessionDataDirectory_;

    HotloadWatchdog hotloadWatchdog_;

public:
    CoreInstance(const QString fingerprintSearchPath,
                 const QString hashSearchPath,
                 const QString sessionDataDirectory,
                 bool forceSessionDataStored)
        : fingerprintSearchPath_(QFileInfo(fingerprintSearchPath).absoluteFilePath())
        , hashSearchPath_(hashSearchPath)
        , fingerprintEnumerator_(fingerprintSearchPath, hashSearchPath + "/" + settings_.trackListFileName)
        , peakStorage_(settings_)
        , peakComparer_(peakStorage_)
        , invertedIndex_(fingerprintEnumerator_, peakStorage_)
        , forceSessionDataStored_(forceSessionDataStored)
        , sessionDataDirectory_(sessionDataDirectory)
        , hotloadWatchdog_(peakStorage_, invertedIndex_, hashSearchPath)
    {
        if (mlockall(MCL_CURRENT | MCL_FUTURE))
        {
            qInfo() << "Unable to lock process memory from swapping";
        }

        if (hashSearchPath.isEmpty() == false && QDir(hashSearchPath).exists() == false)
        {
            QDir dir;
            dir.mkpath(hashSearchPath);
        }
    }

    void LoadFingerprints(size_t nThreads)
    {
        std::cout << "Building inverted index..." << std::endl;

        if (QFileInfo(fingerprintSearchPath_).isDir())
        {
            if (invertedIndex_.LoadSnapshot(hashSearchPath_) == false)
            {
                invertedIndex_.ResetIndex();
                std::cout << "Inverted index inconsistency detected. Forced to rebuild." << std::endl;
            }

            std::vector<std::unique_ptr<LutLoader>> lutLoaders;

            InitLutLoaders(lutLoaders, nThreads);
            size_t totalTracksLoaded = PollLoaders(lutLoaders);

            std::cout << std::endl
                      << "Index was built successfully. Total number of fingerprints loaded: " << totalTracksLoaded << std::endl;
        }
        else
        {
            std::cerr << "Unable to load fingerprints by the path has provided: " << fingerprintSearchPath_.toStdString() << std::endl;
            return;
        }

        std::cout << std::endl;
    }

    FingerprintEnumerator& ModifyFingerprintEnumerator() override { return fingerprintEnumerator_; }

    InvertedIndex& AccessInvertedIndex() override { return invertedIndex_; }

    const PeakStorage& AccessPeakStorage() const override { return peakStorage_; }

    InvertedIndex& ModifyInvertedIndex() override { return invertedIndex_; }

    PeakStorage& ModifyPeakStorage() override { return peakStorage_; }

    const QString& GetFingerprintBasePath() const override { return fingerprintSearchPath_; }

    const std::vector<LutResult> ComparePeaks(const std::unordered_map<uint16_t, std::vector<uint16_t>>& fragmentPeaksGrouped,
                                              const std::vector<uint32_t>& toTrackIndexes) const override
    {
        return peakComparer_.Compare(fragmentPeaksGrouped, toTrackIndexes);
    }

    QString GetFileNameByIndex(size_t fileIndex) override
    {
        auto fileName = fingerprintEnumerator_.GetFileNameByIndex(fileIndex);

        return fileName.isEmpty() ? "!invalid_file_index" : fileName;
    }

    void DumpSessionData(dePhonica::Buffers::SingleBuffer<PCMTYPE>& sessionBuffer,
                         QString logLines,
                         bool areSessionDataStored) const override
    {
        if (areSessionDataStored == false && forceSessionDataStored_ == false)
        {
            return;
        }

        if (sessionDataDirectory_.isEmpty())
        {
            return;
        }

        auto outputFileName = QString("session_%1_%2")
                                  .arg(QDateTime::currentDateTime().toString())
                                  .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))
                                  .replace('.', '_')
                                  .replace(':', '_')
                                  .replace('-', '_')
                                  .replace(' ', '_');

        auto outputPathFileName = QString("%1/%2").arg(sessionDataDirectory_).arg(outputFileName);

        {
            QFile pcmOutputFile(outputPathFileName + ".pcm");
            pcmOutputFile.open(QFile::WriteOnly);
            pcmOutputFile.write(reinterpret_cast<const char*>(sessionBuffer.BufferDataConst().data()),
                                sizeof(PCMTYPE) * sessionBuffer.DataLengthSamples());
        }

        {
            QFile pcmOutputFile(outputPathFileName + ".log");
            pcmOutputFile.open(QFile::WriteOnly);
            pcmOutputFile.write(logLines.toUtf8());
        }
    }

    void HotloadFingerprints(const QStringList& filesToLoad) override
    {
        fingerprintEnumerator_.AppendUnmappedFiles(filesToLoad);

        LutLoader lutLoader(fingerprintSearchPath_, filesToLoad, fingerprintEnumerator_, peakStorage_, invertedIndex_, settings_);

        if (lutLoader.wait(FINGERPRINT_LOAD_TIMEOUT_MILLISECONDS) == false)
        {
            lutLoader.terminate();
            throw CoreException("Unable to load incoming fingerprint - timeout while updating in-memory indexes");
        }
        else
        {
            if (lutLoader.GetFilesLoaded() != 1)
            {
                throw CoreException("Unable to load incoming fingerprint - loading failed");
            }
        }

        QThread::msleep(10);
    }

    void HotUnloadFingerprints(const QStringList& filesToUnload) override
    {
        LutLoader lutLoader("", QStringList(), fingerprintEnumerator_, peakStorage_, invertedIndex_, settings_);

        for (const auto& fileName : filesToUnload)
        {
            lutLoader.UnindexFile(fileName);
        }
    }

    size_t GetPreSearchHistogrammBufferSize() const override
    {
        return AccessPeakStorage().GetTotalChunkCount() / settings_.SearchHistogrammSearchStageReduction / 4 +
               AccessPeakStorage().GetMaxTrackIndex() * (4 + QThread::idealThreadCount());
    }

private:
    void InitLutLoaders(std::vector<std::unique_ptr<LutLoader>>& lutLoaders, size_t nThreads)
    {
        auto filesEnumerated = fingerprintEnumerator_.toStringList();

        if (filesEnumerated.size() < 1)
        {
            return;
        }

        if (filesEnumerated.size() < 1000)
        {
            nThreads = 1;
        }

        size_t filesPerLoader = filesEnumerated.size() / nThreads;
        size_t fileIndexPointer = 0;

        for (size_t n = 0; n < nThreads; n++)
        {
            size_t endIndexPointer = fileIndexPointer + filesPerLoader;

            if ((filesEnumerated.size() - fileIndexPointer) < filesPerLoader * 2)
            {
                endIndexPointer = filesEnumerated.size();
            }

            QStringList partialList = filesEnumerated.mid(fileIndexPointer, endIndexPointer - fileIndexPointer);
            lutLoaders.push_back(std::make_unique<LutLoader>(
                fingerprintSearchPath_, partialList, fingerprintEnumerator_, peakStorage_, invertedIndex_, settings_));

            fileIndexPointer = endIndexPointer;
        }
    }

    size_t PollLoaders(const std::vector<std::unique_ptr<LutLoader>>& lutLoaders)
    {
        QDateTime startDateTime = QDateTime::currentDateTime();
        size_t totalTracksLoaded;

        QThread::sleep(1);

        auto totalFilesCount = fingerprintEnumerator_.GetTotalFilesCount();

        if (totalFilesCount < 1 || lutLoaders.size() < 1)
        {
            std::cout << "No fingerprints to load found - initializing with an empty storage." << std::endl;
            return 0;
        }

        while (true)
        {
            std::string infoString;

            totalTracksLoaded = 0;

            bool isAnyRunning = false;
            for (auto& lutLoader : lutLoaders)
            {
                isAnyRunning |= lutLoader->isRunning();

                totalTracksLoaded += lutLoader->GetFilesLoaded();
                infoString += QString("[%1/%2] ").arg(lutLoader->GetFilesLoaded()).arg(lutLoader->GetFilesTotal()).toStdString();
            }

            auto secondsElapsed = static_cast<double>(startDateTime.msecsTo(QDateTime::currentDateTime())) / 1000.0;
            auto filesPerSecond = totalTracksLoaded / secondsElapsed;

            auto remainTime = QTime(0, 0).addSecs((totalFilesCount - totalTracksLoaded) / filesPerSecond);

            auto totalTracks = QString(" Total: [%1/%2] FPS: %3, remain: %4     ")
                                   .arg(totalTracksLoaded)
                                   .arg(totalFilesCount)
                                   .arg(filesPerSecond)
                                   .arg(remainTime.toString(Qt::TextDate))
                                   .toStdString();

            std::cout << infoString << totalTracks << "\r";
            std::flush(std::cout);

            if (!isAnyRunning)
            {
                break;
            }

            QThread::msleep(500);
        }

        return totalTracksLoaded;
    }
};

} // namespace dePhonica::Core

#endif // COREINSTANCE_H
