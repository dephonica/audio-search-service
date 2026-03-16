/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef INVERTEDINDEX_H
#define INVERTEDINDEX_H

#include <stdint.h>

#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>
#include <QThread>

#include "CoreException.h"
#include "Engine/MusicSettings.h"
#include "Engine/PeakStorage.h"
#include "FingerprintEnumerator.h"
#include "Measurements/TimeMeasure.h"

namespace dePhonica::MusicSearch {

using namespace dePhonica::Core;

class InvertedIndex
{
private:
    MusicSettings settings_;

    QMutex lock_;

    FingerprintEnumerator& fingerprintEnumerator_;
    PeakStorage& peakStorage_;

    std::vector<uint8_t>* lutIndex16bit_;

    std::unique_ptr<uint32_t[]> lutIndexTrackCount_;
    std::unique_ptr<uint8_t[]> lutIndexWasUpdated_;
    std::unique_ptr<uint8_t[]> lutIndex16bitAffectedFlags_;

    size_t hashCount_;
    size_t hash16bitCount_ = 0;

    QMutex lastModificationLock_;
    QDateTime lastModificationTimestamp_;

public:
    InvertedIndex(FingerprintEnumerator& fingerprintEnumerator, PeakStorage& peakStorage)
        : fingerprintEnumerator_(fingerprintEnumerator)
        , peakStorage_(peakStorage)
        , lutIndex16bit_(new std::vector<uint8_t>[settings_.LutHashCount])
        , lutIndexTrackCount_(new uint32_t[settings_.LutHashCount])
        , lutIndexWasUpdated_(new uint8_t[settings_.LutHashCount])
        , lutIndex16bitAffectedFlags_(new uint8_t[settings_.LutHashCount])
        , hashCount_(0)
    {
        ResetIndex();
    }

    ~InvertedIndex() { delete[] lutIndex16bit_; }

    QDateTime GetLastModificationTimestamp()
    {
        QMutexLocker lock(&lastModificationLock_);
        return lastModificationTimestamp_;
    }

    void Push(const uint32_t trackIndex, const uint8_t* const hashBitmapSize, const uint32_t** const hashBitmapStorage)
    {
        UpdateLastModificationTimestamp();

        lock_.lock();

        for (uint32_t n = 0; n < settings_.LutHashCount; n++)
        {
            auto hashLineSize = hashBitmapSize[n];

            if (hashLineSize == 0 || lutIndex16bitAffectedFlags_[n] == 1)
            {
                continue;
            }

            bool is24bitLine = (hashLineSize & 0x80) != 0;

            lutIndexTrackCount_[n]++;
            lutIndexWasUpdated_[n] = 1;

            if (is24bitLine)
            {
                continue;
            }

            const uint32_t* hashLinePointer = hashBitmapStorage[n];
            auto& lutLineVector = lutIndex16bit_[n];

            hash16bitCount_++;

            uint32_t hashLinePrefix = trackIndex;

            std::copy(reinterpret_cast<const uint8_t*>(&hashLinePrefix),
                      reinterpret_cast<const uint8_t*>(&hashLinePrefix) + 3,
                      std::back_inserter(lutLineVector));

            uint32_t chunkIndex = *hashLinePointer;

            std::copy(reinterpret_cast<const uint8_t*>(&chunkIndex),
                      reinterpret_cast<const uint8_t*>(&chunkIndex) + 2,
                      std::back_inserter(lutLineVector));

            hashCount_++;
        }

        lock_.unlock();
    }

    void Delete(const uint32_t trackIndex, const uint8_t* const hashBitmapSize)
    {
        UpdateLastModificationTimestamp();

        lock_.lock();

        for (uint32_t n = 0; n < settings_.LutHashCount; n++)
        {
            auto hashLineSize = hashBitmapSize[n];

            if (hashLineSize == 0)
            {
                continue;
            }

            bool is24bitLine = (hashLineSize & 0x80) != 0;

            lutIndexTrackCount_[n]--;
            lutIndexWasUpdated_[n] = 1;

            if (is24bitLine)
            {
                continue;
            }

            auto& lutLineVector = lutIndex16bit_[n];

            hash16bitCount_--;

            auto lutLineSizeBytes = lutLineVector.size();

            for (uint32_t i = 0; i < lutLineSizeBytes; i += 5)
            {
                uint32_t lutTrackIndex = 0;
                uint8_t* lutTrackIndexBytes = reinterpret_cast<uint8_t*>(&lutTrackIndex);

                lutTrackIndexBytes[0] = lutLineVector[i];
                lutTrackIndexBytes[1] = lutLineVector[i + 1];
                lutTrackIndexBytes[2] = lutLineVector[i + 2];

                if (lutTrackIndex != trackIndex)
                {
                    continue;
                }

                memcpy(&lutLineVector[i], &lutLineVector[i + 5], lutLineSizeBytes - 5 * (i + 1));
                break;
            }

            hashCount_--;
        }

        lock_.unlock();
    }

    void Finalize()
    {
        std::cout << "Finalizing inverted index storage..." << std::endl;

        {
            QMutexLocker lock(&lastModificationLock_);
            lastModificationTimestamp_ = QDateTime();
        }

        QMutexLocker lock(&lock_);

        std::cout << "Total hashes loaded: " << hashCount_ << std::endl;

        auto maxTrackCount = peakStorage_.GetTracksCount();
        auto affectedHashTrackCount = maxTrackCount / 10;

        for (size_t n = 0; n < settings_.LutHashCount; n++)
        {
            if (lutIndexTrackCount_[n] >= affectedHashTrackCount)
            {
                // Remove affected hashes
                lutIndex16bit_[n].clear();
                lutIndex16bitAffectedFlags_[n] = 1;
            }
        }
    }

    bool LoadSnapshot(const QString& hashesDirectory)
    {
        size_t maxFingerprintIndex = fingerprintEnumerator_.GetMaxMappedFingerprintIndex();

        try
        {
            uint32_t hashIndex = 0;

            for (size_t n = 0; n < settings_.LutHashCount; n += 256)
            {
                std::cout << "Loading snapshot of the LUT table... [" << (1 + n * 100 / settings_.LutHashCount) << "%]\r";

                auto snapshotFilePath = QString("%1/%2").arg(hashesDirectory).arg(n >> 16, 2, 16, QChar('0'));
                auto snapshotFilePathName = QString("%1/%2.lut").arg(snapshotFilePath).arg((n >> 8) & 0xff, 2, 16, QChar('0'));

                if (QFile(snapshotFilePathName).exists() == false)
                {
                    throw CoreException("Warning: Unable to load snapshot of the LUT table - invalid directory structure");
                }

                QFile inputFile(snapshotFilePathName);
                inputFile.open(QFile::ReadOnly);

                if (inputFile.isOpen() == false)
                {
                    throw CoreException("Warning: Unable to load snapshot of the LUT table - unable to open file");
                }

                for (size_t m = 0; m < 256; m++, hashIndex++)
                {
                    // 16 bit line
                    uint32_t lineItemsCount;
                    inputFile.read(reinterpret_cast<char*>(&lineItemsCount), sizeof(lineItemsCount));

                    if (lineItemsCount > 0)
                    {
                        hash16bitCount_ += lineItemsCount / 5;

                        // Align LUT index lines to 128 bit top bound
                        size_t lutLineSizeModule = lineItemsCount % 16;

                        lutIndex16bit_[hashIndex].reserve(lineItemsCount + (lutLineSizeModule > 0 ? 16 - lutLineSizeModule : 0));
                        auto lineData = inputFile.read(lineItemsCount);
                        std::copy(lineData.begin(), lineData.end(), std::back_inserter(lutIndex16bit_[hashIndex]));

                        char* lineDataPointer = lineData.data();

                        for (int k = 0; k < (lineData.size() / 5); k++)
                        {
                            uint32_t trackIndex = (*reinterpret_cast<const uint32_t*>(lineDataPointer)) & 0x00ffffff;
                            lineDataPointer = lineDataPointer + 5;

                            if (trackIndex > maxFingerprintIndex)
                            {
                                std::cout << "Warning! Invalid track index in the lookup table: " << trackIndex << " of "
                                          << maxFingerprintIndex << std::endl;
                                return false;
                            }
                        }
                    }
                    else
                    {
                        lutIndex16bitAffectedFlags_[hashIndex] = 1;
                    }
                }
            }
        }
        catch (CoreException& ex)
        {
            std::cout << std::endl << ex.what() << std::endl;
            fingerprintEnumerator_.MarkAllUnmapped();
            return false;
        }

        hashCount_ = hash16bitCount_;

        return true;
    }

    void ResetIndex()
    {
        memset(lutIndexTrackCount_.get(), 0, sizeof(uint32_t) * settings_.LutHashCount);
        memset(lutIndexWasUpdated_.get(), 0, settings_.LutHashCount);
        memset(lutIndex16bitAffectedFlags_.get(), 0, settings_.LutHashCount);

        hashCount_ = 0;
        hash16bitCount_ = 0;

        for (size_t n = 0; n < settings_.LutHashCount; n++)
        {
            lutIndex16bit_[n].clear();
        }
    }

    void SaveSnapshot(const QString& hashesDirectory)
    {
        QMutexLocker lock(&lock_);

        if (hashesDirectory == "")
        {
            return;
        }

        uint32_t hashIndex = 0;

        for (size_t n = 0; n < settings_.LutHashCount; n += 256)
        {
            std::cout << "Saving snapshot of the LUT table... [" << (1 + n * 100 / settings_.LutHashCount) << "%]\r";

            bool isIndexUpdated = false;

            for (size_t m = 0; m < 256; m++)
            {
                if (lutIndexWasUpdated_[hashIndex + m])
                {
                    isIndexUpdated = true;
                    break;
                }
            }

            if (isIndexUpdated == false)
            {
                continue;
            }

            auto snapshotFilePath = QString("%1/%2").arg(hashesDirectory).arg(n >> 16, 2, 16, QChar('0'));
            auto snapshotFilePathName = QString("%1/%2.lut").arg(snapshotFilePath).arg((n >> 8) & 0xff, 2, 16, QChar('0'));

            if (QDir(snapshotFilePath).exists() == false)
            {
                QDir dir;
                dir.mkpath(snapshotFilePath);
            }

            QFile outputFile(snapshotFilePathName);
            outputFile.open(QFile::WriteOnly);

            if (outputFile.isOpen() == false)
            {
                std::cout << std::endl << "ERROR: Unable to save snapshot of the LUT table" << std::endl;
                return;
            }

            for (size_t m = 0; m < 256; m++, hashIndex++)
            {
                // 16 bit line
                uint32_t lineItemsCount = lutIndex16bit_[hashIndex].size();
                outputFile.write(reinterpret_cast<const char*>(&lineItemsCount), sizeof(lineItemsCount));
                outputFile.write(reinterpret_cast<const char*>(lutIndex16bit_[hashIndex].data()), lineItemsCount);
            }
        }

        fingerprintEnumerator_.SaveMapping();
    }

    void Dump(const QString& fileName)
    {
        QFile outfile(fileName);
        outfile.open(QFile::WriteOnly);

        if (outfile.isOpen() == false)
        {
            std::cout << "Unable to open file to dump inverted index statisticts. File path-name: " << fileName.toStdString() << std::endl;
            return;
        }

        for (size_t n = 0; n < settings_.LutHashCount; n++)
        {
            char buff[256];
            sprintf(buff, "%d\t%d\n", static_cast<uint32_t>(lutIndex16bit_[n].size()), lutIndexTrackCount_[n]);

            outfile.write(buff, strlen(buff));
        }
    }

    void Search(const uint32_t workerIndex, const uint32_t workersCount, const std::vector<uint64_t>& hashes, uint32_t** const histogramms)
    {
        {
            // Prevent to start search when tracks are hotloads
            QMutexLocker lock(&lock_);
        }

        SearchInternal(workerIndex, workersCount, hashes, histogramms);
    }

private:
    inline void SearchInternal(const uint32_t workerIndex,
                               const uint32_t workersCount,
                               const std::vector<uint64_t>& hashes,
                               uint32_t** const histogramms) const __attribute__((always_inline))
    {
        const uint32_t hashCount = hashes.size();
        const uint64_t* hashPointer = hashes.data();

        uint32_t searchHistogrammReduction = settings_.SearchHistogrammSearchStageReduction;

        for (uint32_t n = 0; n < hashCount; n++)
        {
            if (QThread::currentThread()->isInterruptionRequested())
            {
                return;
            }

            uint64_t hashToSearchComposed = *hashPointer;
            hashPointer = hashPointer + 1;

            uint32_t hashToSearch = static_cast<uint32_t>(hashToSearchComposed >> 32);
            int hashToSearchChunkIndex = static_cast<int>(hashToSearchComposed);

            const auto& hashLutLineVector16 = lutIndex16bit_[hashToSearch];
            const uint32_t hashLutLineSize16 = hashLutLineVector16.size();

            if (hashLutLineSize16 == 0)
            {
                continue;
            }

            const uint8_t* hashLutLinePointer16 = hashLutLineVector16.data();
            const uint8_t* hashLutLineEndPointer16 = hashLutLinePointer16 + hashLutLineSize16;

            if (hashLutLineSize16 % 3 == 0)
            {
                ProcessTripleSizeVector(hashToSearchChunkIndex,
                                        hashLutLinePointer16,
                                        hashLutLineEndPointer16,
                                        histogramms,
                                        searchHistogrammReduction,
                                        workerIndex,
                                        workersCount);
            }
            else if ((hashLutLineSize16 & 1) == 0)
            {
                ProcessEvenSizeVector(hashToSearchChunkIndex,
                                      hashLutLinePointer16,
                                      hashLutLineEndPointer16,
                                      histogramms,
                                      searchHistogrammReduction,
                                      workerIndex,
                                      workersCount);
            }
            else
            {
                ProcessOddSizeVector(hashToSearchChunkIndex,
                                     hashLutLinePointer16,
                                     hashLutLineEndPointer16,
                                     histogramms,
                                     searchHistogrammReduction,
                                     workerIndex,
                                     workersCount);
            }
        }
    }

    inline void ProcessOddSizeVector(int hashToSearchChunkIndex,
                                     const uint8_t* hashLutLinePointer16,
                                     const uint8_t* hashLutLineEndPointer16,
                                     uint32_t** const histogramms,
                                     uint32_t searchHistogrammReduction,
                                     uint32_t workerIndex,
                                     uint32_t workersCount) const __attribute__((always_inline))
    {
        while (hashLutLinePointer16 < hashLutLineEndPointer16)
        {
            uint64_t data = (*reinterpret_cast<const uint64_t*>(hashLutLinePointer16));
            hashLutLinePointer16 = hashLutLinePointer16 + 5;

            uint32_t trackIndex = data & 0x00ffffff;
            auto* trackHistogramm = histogramms[trackIndex];

            int histogrammOffset = static_cast<int>((data >> 24) & 0xffff) - hashToSearchChunkIndex;

            if (histogrammOffset > 0)
            {
                uint32_t histogrammRawPosition = histogrammOffset / searchHistogrammReduction;
                uint32_t histogrammPosition = workersCount + histogrammRawPosition / 4;

                uint32_t byteShiftBits = (histogrammRawPosition & 3) * 8;
                uint32_t newValue = (__sync_add_and_fetch(&trackHistogramm[histogrammPosition], 1 << byteShiftBits) >> byteShiftBits) &
                                    0xff;

                if (newValue > trackHistogramm[workerIndex])
                {
                    trackHistogramm[workerIndex] = newValue;
                }
            }
        }
    }

    inline void ProcessEvenSizeVector(int hashToSearchChunkIndex,
                                      const uint8_t* hashLutLinePointer16,
                                      const uint8_t* hashLutLineEndPointer16,
                                      uint32_t** const histogramms,
                                      uint32_t searchHistogrammReduction,
                                      uint32_t workerIndex,
                                      uint32_t workersCount) const __attribute__((always_inline))
    {
        while (hashLutLinePointer16 < hashLutLineEndPointer16)
        {
            uint64_t data = (*reinterpret_cast<const uint64_t*>(hashLutLinePointer16));
            hashLutLinePointer16 = hashLutLinePointer16 + 5;
            uint64_t data2 = (*reinterpret_cast<const uint64_t*>(hashLutLinePointer16));
            hashLutLinePointer16 = hashLutLinePointer16 + 5;

            uint32_t trackIndex = data & 0x00ffffff;
            uint32_t trackIndex2 = data2 & 0x00ffffff;

            int histogrammOffset = static_cast<int>((data >> 24) & 0xffff) - hashToSearchChunkIndex;
            int histogrammOffset2 = static_cast<int>((data2 >> 24) & 0xffff) - hashToSearchChunkIndex;

            if (histogrammOffset > 0)
            {
                auto* trackHistogramm = histogramms[trackIndex];

                uint32_t histogrammRawPosition = histogrammOffset / searchHistogrammReduction;
                uint32_t histogrammPosition = workersCount + histogrammRawPosition / 4;

                uint32_t byteShiftBits = (histogrammRawPosition & 3) * 8;
                uint32_t newValue = (__sync_add_and_fetch(&trackHistogramm[histogrammPosition], 1 << byteShiftBits) >> byteShiftBits) &
                                    0xff;

                if (newValue > trackHistogramm[workerIndex])
                {
                    trackHistogramm[workerIndex] = newValue;
                }
            }

            if (histogrammOffset2 > 0)
            {
                auto* trackHistogramm2 = histogramms[trackIndex2];

                uint32_t histogrammRawPosition = histogrammOffset2 / searchHistogrammReduction;
                uint32_t histogrammPosition = workersCount + histogrammRawPosition / 4;

                uint32_t byteShiftBits = (histogrammRawPosition & 3) * 8;
                uint32_t newValue = (__sync_add_and_fetch(&trackHistogramm2[histogrammPosition], 1 << byteShiftBits) >> byteShiftBits) &
                                    0xff;

                if (newValue > trackHistogramm2[workerIndex])
                {
                    trackHistogramm2[workerIndex] = newValue;
                }
            }
        }
    }

    inline void ProcessTripleSizeVector(int hashToSearchChunkIndex,
                                        const uint8_t* hashLutLinePointer16,
                                        const uint8_t* hashLutLineEndPointer16,
                                        uint32_t** const histogramms,
                                        uint32_t searchHistogrammReduction,
                                        uint32_t workerIndex,
                                        uint32_t workersCount) const __attribute__((always_inline))
    {
        while (hashLutLinePointer16 < hashLutLineEndPointer16)
        {
            __int128 data = (*reinterpret_cast<const __int128*>(hashLutLinePointer16));
            hashLutLinePointer16 = hashLutLinePointer16 + 15;

            uint32_t trackIndex = data & 0x00ffffff;
            uint32_t trackIndex2 = (data >> 40) & 0x00ffffff;
            uint32_t trackIndex3 = (data >> 80) & 0x00ffffff;

            int histogrammOffset = static_cast<int>((data >> 24) & 0xffff) - hashToSearchChunkIndex;
            int histogrammOffset2 = static_cast<int>((data >> (40 + 24)) & 0xffff) - hashToSearchChunkIndex;
            int histogrammOffset3 = static_cast<int>((data >> (80 + 24)) & 0xffff) - hashToSearchChunkIndex;

            if (histogrammOffset > 0)
            {
                auto* trackHistogramm = histogramms[trackIndex];

                uint32_t histogrammRawPosition = histogrammOffset / searchHistogrammReduction;
                uint32_t histogrammPosition = workersCount + histogrammRawPosition / 4;

                uint32_t byteShiftBits = (histogrammRawPosition & 3) * 8;
                uint32_t newValue = (__sync_add_and_fetch(&trackHistogramm[histogrammPosition], 1 << byteShiftBits) >> byteShiftBits) &
                                    0xff;

                if (newValue > trackHistogramm[workerIndex])
                {
                    trackHistogramm[workerIndex] = newValue;
                }
            }

            if (histogrammOffset2 > 0)
            {
                auto* trackHistogramm2 = histogramms[trackIndex2];

                uint32_t histogrammRawPosition = histogrammOffset2 / searchHistogrammReduction;
                uint32_t histogrammPosition = workersCount + histogrammRawPosition / 4;

                uint32_t byteShiftBits = (histogrammRawPosition & 3) * 8;
                uint32_t newValue = (__sync_add_and_fetch(&trackHistogramm2[histogrammPosition], 1 << byteShiftBits) >> byteShiftBits) &
                                    0xff;

                if (newValue > trackHistogramm2[workerIndex])
                {
                    trackHistogramm2[workerIndex] = newValue;
                }
            }

            if (histogrammOffset3 > 0)
            {
                auto* trackHistogramm3 = histogramms[trackIndex3];

                uint32_t histogrammRawPosition = histogrammOffset3 / searchHistogrammReduction;
                uint32_t histogrammPosition = workersCount + histogrammRawPosition / 4;

                uint32_t byteShiftBits = (histogrammRawPosition & 3) * 8;
                uint32_t newValue = (__sync_add_and_fetch(&trackHistogramm3[histogrammPosition], 1 << byteShiftBits) >> byteShiftBits) &
                                    0xff;

                if (newValue > trackHistogramm3[workerIndex])
                {
                    trackHistogramm3[workerIndex] = newValue;
                }
            }
        }
    }

    void UpdateLastModificationTimestamp()
    {
        QMutexLocker lock(&lastModificationLock_);
        lastModificationTimestamp_ = QDateTime::currentDateTime();
    }
};

} // namespace dePhonica::MusicSearch

#endif // INVERTEDINDEX_H
