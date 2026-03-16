/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef LUTLOADER_H
#define LUTLOADER_H

#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStringList>
#include <QThread>
#include <QTime>

#include "Engine/Fingerprinter.h"
#include "Engine/InvertedIndex.h"
#include "Engine/MusicSettings.h"
#include "Engine/PeakDescription.h"
#include "Engine/PeakStorage.h"
#include "FingerprintEnumerator.h"

namespace dePhonica::Core {

using namespace dePhonica::MusicSearch;

class LutLoader : public QThread
{
    Q_OBJECT

private:
    QMutex lock_;

    const QString fingerprintsBasePath_;
    QStringList filesToLoad_;

    size_t filesLoaded_;

    FingerprintEnumerator& fingerprintEnumerator_;
    PeakStorage& peakStorage_;
    InvertedIndex& invertedIndex_;

    const MusicSettings& settings_;

    uint8_t* hashBitmapIndex_;
    uint32_t** hashBitmapStorage_;

public:
    LutLoader(const QString& fingerprintsBasePath,
              const QStringList& filesToLoad,
              FingerprintEnumerator& fingerprintEnumerator,
              PeakStorage& peakStorage,
              InvertedIndex& invertedIndex,
              const MusicSettings& settings)
        : fingerprintsBasePath_(QFileInfo(fingerprintsBasePath).absoluteFilePath())
        , filesToLoad_(filesToLoad)
        , filesLoaded_(0)
        , fingerprintEnumerator_(fingerprintEnumerator)
        , peakStorage_(peakStorage)
        , invertedIndex_(invertedIndex)
        , settings_(settings)

    {
        hashBitmapIndex_ = new uint8_t[settings_.LutHashCount];
        hashBitmapStorage_ = new uint32_t*[settings_.LutHashCount];

        for (size_t n = 0; n < settings_.LutHashCount; n++)
        {
            hashBitmapStorage_[n] = new uint32_t[settings_.MaxPeaksPerLutHash];
        }

        if (filesToLoad.size() > 0)
        {
            start();
        }
    }

    ~LutLoader()
    {
        for (size_t n = 0; n < settings_.LutHashCount; n++)
        {
            delete[] hashBitmapStorage_[n];
        }

        delete[] hashBitmapStorage_;
        delete[] hashBitmapIndex_;
    }

    size_t GetFilesTotal() const { return filesToLoad_.size(); }

    size_t GetFilesLoaded()
    {
        QMutexLocker locker(&lock_);
        return filesLoaded_;
    }

    void run() override
    {
        auto fileIterator = filesToLoad_.begin();

        // Load files
        lock_.lock();
        filesLoaded_ = 0;
        lock_.unlock();

        while (QThread::currentThread()->isInterruptionRequested() == false && fileIterator != filesToLoad_.end())
        {
            int isFileLoaded = LoadFingerprintFile(QFileInfo(*fileIterator).absoluteFilePath().mid(fingerprintsBasePath_.length()));
            fileIterator++;

            lock_.lock();
            filesLoaded_ += isFileLoaded;
            lock_.unlock();
        }
    }

    void UnindexFile(const QString& fileName)
    {
        auto trackIndex = fingerprintEnumerator_.GetIndexByFileName(fileName);
        auto trackPeaks = peakStorage_.GetTrackPeaks(trackIndex);
        auto trackChunksCount = peakStorage_.GetTrackChunksCount(trackIndex);

        std::unordered_map<uint16_t, std::vector<uint16_t>> peaksMapped;

        for (size_t n = 0; n < settings_.FrequencyPoints; n++)
        {
            uint16_t* bandVector = trackPeaks[n];
            uint32_t bandVectorSize = *reinterpret_cast<uint32_t*>(bandVector);

            bandVector = bandVector + 2;    // Skip 2*uint16_t = uint32_t

            auto& targetVector = peaksMapped[n];

            for (size_t peak = 0; peak < bandVectorSize; peak++)
            {
                uint16_t peakOffset = *bandVector;
                bandVector = bandVector + 1;

                targetVector.push_back(peakOffset);
            }
        }

        Fingerprinter::ConvertPeaksToPairBitmap(settings_, peaksMapped, trackChunksCount, hashBitmapIndex_, hashBitmapStorage_);
        invertedIndex_.Delete(trackIndex, hashBitmapIndex_);
        peakStorage_.RemoveTrackPeaks(trackIndex);
    }

private:
    int LoadFingerprintFile(const QString& filePathName)
    {
        auto lutSourceInfo = fingerprintEnumerator_.GetLutSourceInfo(filePathName);

        lutSourceInfo.IsValid = false;
        lutSourceInfo.IsLoaded = false;
        lutSourceInfo.ErrorMessage = "ok";

        QFile inputFile(fingerprintsBasePath_ + filePathName);
        if (inputFile.open(QFile::ReadOnly) == false)
        {
            lutSourceInfo.ErrorMessage = "Unable to open file";
            return 0;
        }

        auto fingerprintBytes = inputFile.readAll();
        auto readPointer = fingerprintBytes.data();

        lutSourceInfo.FileSize = inputFile.size();

        int fingerprintVersion = *reinterpret_cast<int*>(readPointer);
        readPointer = readPointer + sizeof(int);

        lutSourceInfo.FileVersion = fingerprintVersion;

        if (fingerprintVersion != settings_.FingerprintVersion)
        {
            lutSourceInfo.ErrorMessage = QString("%1 - unable to load different version of fingerprint").arg(filePathName);
            std::cout << std::endl << lutSourceInfo.ErrorMessage.toStdString();
            fingerprintEnumerator_.UpdateLutSourceItem(lutSourceInfo);
            return 0;
        }

        lutSourceInfo.FingerprintFileMd5 = QCryptographicHash::hash(fingerprintBytes, QCryptographicHash::Md5).toHex().toLower();

        auto maxItemsInFile = fingerprintBytes.size() / (sizeof(uint16_t) + sizeof(uint8_t));

        uint32_t maxPeakIndex = 0;
        size_t totalPeaksCount = 0;

        std::unordered_map<uint16_t, std::vector<uint16_t>> peaksMapped;

        for (size_t n = 0; n < settings_.FrequencyPoints; n++)
        {
            uint16_t bandIndex = *reinterpret_cast<uint16_t*>(readPointer);
            readPointer = readPointer + sizeof(uint16_t);

            if (bandIndex != n)
            {
                lutSourceInfo.ErrorMessage = QString("%1 - broken file, invalid band index").arg(filePathName);
                std::cout << std::endl << lutSourceInfo.ErrorMessage.toStdString();
                fingerprintEnumerator_.UpdateLutSourceItem(lutSourceInfo);
                return 0;
            }

            uint32_t peaksCount = *reinterpret_cast<uint32_t*>(readPointer);
            readPointer = readPointer + sizeof(uint32_t);

            if (peaksCount > maxItemsInFile)
            {
                lutSourceInfo.ErrorMessage = QString("%1 - broken file, invalid peaks count").arg(filePathName);
                std::cout << std::endl << lutSourceInfo.ErrorMessage.toStdString();
                fingerprintEnumerator_.UpdateLutSourceItem(lutSourceInfo);
                return 0;
            }

            auto& bandVector = peaksMapped[n];

            uint32_t peakIndex = 0;

            for (size_t peak = 0; peak < peaksCount; peak++)
            {
                uint16_t peakOffset = *reinterpret_cast<uint16_t*>(readPointer);
                readPointer = readPointer + sizeof(uint16_t);

                //float peakCutoff = static_cast<float>(*reinterpret_cast<uint8_t*>(readPointer)) / 10.0;
                readPointer = readPointer + sizeof(uint8_t);

                peakIndex += peakOffset;
                bandVector.push_back(peakOffset);

                if (peakIndex > maxPeakIndex)
                {
                    maxPeakIndex = peakIndex;
                }
            }

            totalPeaksCount += peaksCount;
        }

        maxPeakIndex++;

        lutSourceInfo.IsValid = true;
        lutSourceInfo.IsLoaded = true;
        lutSourceInfo.ChunksInFile = maxPeakIndex;

        peakStorage_.StoreTrackPeaks(lutSourceInfo.FileIndex, peaksMapped, totalPeaksCount, maxPeakIndex);

        fingerprintEnumerator_.UpdateLutSourceItem(lutSourceInfo);

        if (lutSourceInfo.IsHashed() == false)
        {
            Fingerprinter::ConvertPeaksToPairBitmap(settings_, peaksMapped, maxPeakIndex, hashBitmapIndex_, hashBitmapStorage_);
            invertedIndex_.Push(lutSourceInfo.FileIndex, hashBitmapIndex_, const_cast<const uint32_t**>(hashBitmapStorage_));
        }

        lutSourceInfo.Source = FingerprintSource::Mapping;
        fingerprintEnumerator_.UpdateLutSourceItem(lutSourceInfo);

        return 1;
    }
};

} // namespace dePhonica::Core

#endif // LUTLOADER_H
