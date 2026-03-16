/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef FINGERPRINTENUMERATOR_H
#define FINGERPRINTENUMERATOR_H

#include <iostream>
#include <map>

#include <QDir>
#include <QMutex>
#include <QMutexLocker>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include <LutSourceInfo.h>
#include "Engine/MusicSettings.h"

#define MIN_FINGERPRINT_INDEX       10

namespace dePhonica::Core {

using namespace dePhonica::MusicSearch;

class FingerprintEnumerator
{
private:
    QMutex lock_;

    QString fingerprintSearchPath_;
    QString fingerprintsMappingFileName_;

    std::map<QString, LutSourceInfo> fingerprintsMapped_;

    bool mustRebuildIndex_;

    int maxFingerprintIndex_ = MIN_FINGERPRINT_INDEX;

public:
    FingerprintEnumerator(const QString fingerprintSearchPath, const QString fingerprintsMappingFileName)
        : fingerprintSearchPath_(QFileInfo(fingerprintSearchPath).absoluteFilePath())
        , fingerprintsMappingFileName_(fingerprintsMappingFileName)
        , mustRebuildIndex_(false)
    {
        LoadFingerprintsMapping(fingerprintsMappingFileName);

        if (mustRebuildIndex_)
        {
            maxFingerprintIndex_ = MIN_FINGERPRINT_INDEX;
            fingerprintsMapped_.clear();
        }

        QStringList enumeratedFingerprints;
        EnumerateFingerprints(true, enumeratedFingerprints);

        AppendUnmappedFiles(enumeratedFingerprints);
    }

    bool MustRebuildIndex() { return mustRebuildIndex_; }

    void AppendUnmappedFiles(const QStringList& listToAppend)
    {
        QMutexLocker locker(&lock_);

        for (const auto& filePathName : listToAppend)
        {
            auto fileName = filePathName.mid(fingerprintSearchPath_.length());

            if (fingerprintsMapped_.find(fileName) != fingerprintsMapped_.end())
            {
                continue;
            }

            maxFingerprintIndex_++;

            LutSourceInfo lutSourceItem;
            lutSourceItem.FileIndex = maxFingerprintIndex_;
            lutSourceItem.Source = FingerprintSource::Enumeration;
            lutSourceItem.FileBasePath = fingerprintSearchPath_;

            auto fileInfo = QFileInfo(filePathName);

            lutSourceItem.FilePathName = fileName;
            lutSourceItem.FingerprintTimestamp = fileInfo.fileTime(QFile::FileModificationTime);

            fingerprintsMapped_[fileName] = lutSourceItem;
        }
    }

    void SaveMapping()
    {
        QMutexLocker locker(&lock_);

        QJsonArray jsonArray;

        for (auto& mapPair : fingerprintsMapped_)
        {
            jsonArray.push_back(QJsonValue({{"index", static_cast<int>(mapPair.second.FileIndex)}, {"filename", mapPair.first}}));
            mapPair.second.Source = FingerprintSource::Mapping;
        }

        QJsonObject mappingObject({{"version", MusicSettings().FingerprintHashVersion}, {"mapping", jsonArray}});

        QFile mappingFile(fingerprintsMappingFileName_);
        mappingFile.open(QFile::WriteOnly);

        mappingFile.write(QJsonDocument(mappingObject).toJson());
    }

    bool RemoveMappedFile(const QString& md5)
    {
        QMutexLocker locker(&lock_);

        for (auto& mapPair : fingerprintsMapped_)
        {
            if (mapPair.second.FingerprintFileMd5 == md5)
            {
                fingerprintsMapped_.erase(mapPair.first);
                return true;
            }
        }

        return false;
    }

    void MarkAllMapped()
    {
        QMutexLocker locker(&lock_);

        for (auto& mapPair : fingerprintsMapped_)
        {
            mapPair.second.Source = FingerprintSource::Mapping;
        }
    }

    void MarkAllUnmapped()
    {
        QMutexLocker locker(&lock_);

        for (auto& mapPair : fingerprintsMapped_)
        {
            mapPair.second.Source = FingerprintSource::Enumeration;
        }
    }

    bool IsTrackMapped(const QString& fingerprintPathName)
    {
        QMutexLocker locker(&lock_);
        auto fingerprintIterator = fingerprintsMapped_.find(fingerprintPathName);
        return fingerprintIterator != fingerprintsMapped_.end() && fingerprintIterator->second.IsHashed();
    }

    int GetMaxMappedFingerprintIndex()
    {
        QMutexLocker locker(&lock_);

        int maxTrackIndex = 0;

        for (auto sourceIterator = fingerprintsMapped_.begin(); sourceIterator != fingerprintsMapped_.end(); ++sourceIterator)
        {
            if (sourceIterator->second.Source == FingerprintSource::Mapping)
            {
                auto trackIndex = sourceIterator->second.FileIndex;

                if (trackIndex > maxTrackIndex)
                {
                    maxTrackIndex = trackIndex;
                }
            }
        }

        return maxTrackIndex;
    }

    LutSourceInfo GetLutSourceInfo(const QString& filePathName)
    {
        QMutexLocker locker(&lock_);

        auto lutItemIterator = fingerprintsMapped_.find(filePathName);

        if (lutItemIterator == fingerprintsMapped_.end())
        {
            return LutSourceInfo::Empty();
        }

        return lutItemIterator->second;
    }

    std::map<QString, LutSourceInfo> GetLutSourceInfoMap()
    {
        QMutexLocker locker(&lock_);
        return std::map<QString, LutSourceInfo>(fingerprintsMapped_);
    }

    QString GetFileNameByIndex(int fingerprintIndex)
    {
        QMutexLocker locker(&lock_);

        for (auto fileIterator = fingerprintsMapped_.begin(); fileIterator != fingerprintsMapped_.end(); ++fileIterator)
        {
            if (fileIterator->second.FileIndex == fingerprintIndex)
            {
                return fileIterator->first;
            }
        }

        return "";
    }

    int GetIndexByFileName(const QString& fileName)
    {
        auto fileIterator = fingerprintsMapped_.find(fileName);
        if (fileIterator == fingerprintsMapped_.end())
        {
            return -1;
        }

        return fileIterator->second.FileIndex;
    }

    int GetTotalFilesCount()
    {
        QMutexLocker locker(&lock_);

        return fingerprintsMapped_.size();
    }

    QStringList toStringList()
    {
        QMutexLocker locker(&lock_);

        QStringList result;

        for (auto fileIterator = fingerprintsMapped_.begin(); fileIterator != fingerprintsMapped_.end(); ++fileIterator)
        {
            result.append(fingerprintSearchPath_ + fileIterator->first);
        }

        return result;
    }

    void UpdateLutSourceItem(LutSourceInfo updated)
    {
        QMutexLocker locker(&lock_);

        auto fileIterator = fingerprintsMapped_.find(updated.FilePathName);
        if (fileIterator == fingerprintsMapped_.end())
        {
            std::cout << "Unable to update LUT source item associated with fingerprint file: " << updated.FilePathName.toStdString() << std::endl;
            return;
        }

        LutSourceInfo* toUpdate = &fileIterator->second;
        toUpdate->FileSize = updated.FileSize;
        toUpdate->Source = updated.Source;
        toUpdate->IsValid = updated.IsValid;
        toUpdate->IsLoaded = updated.IsLoaded;
        toUpdate->FileVersion = updated.FileVersion;
        toUpdate->ChunksInFile = updated.ChunksInFile;
        toUpdate->ErrorMessage = updated.ErrorMessage;
        toUpdate->FingerprintFileMd5 = updated.FingerprintFileMd5;
    }

private:
    void LoadFingerprintsMapping(const QString& fingerprintsMappingFileName)
    {
        std::cout << "Loading fingerprints mapping from file: " << fingerprintsMappingFileName.toStdString() << std::endl;

        QFile mappingFile(fingerprintsMappingFileName);

        if (mappingFile.exists() == false)
        {
            std::cout << "Fingerprint mapping file is not exist. Forced rebuild." << std::endl;
            mustRebuildIndex_ = true;
            return;
        }

        if (mappingFile.open(QFile::ReadOnly) == false)
        {
            std::cout << "Unable to open fingerprint mapping file. Forced rebuild." << std::endl;
            mustRebuildIndex_ = true;
            return;
        }

        auto mappingJson = QJsonDocument::fromJson(mappingFile.readAll());

        if (mappingJson["version"].toInt() != MusicSettings().FingerprintHashVersion)
        {
            std::cout << "Invalid LUT snapshot version. Forced rebuild." << std::endl;
            mustRebuildIndex_ = true;
            return;
        }

        const auto mappedArray = mappingJson["mapping"].toArray();

        for (const auto& filePair : mappedArray)
        {
            auto filePairObject = filePair.toObject();
            auto fileIndex = filePairObject["index"].toInt();

            auto filePathName = fingerprintSearchPath_ + filePairObject["filename"].toString();

            LutSourceInfo lutSourceItem;
            lutSourceItem.FileIndex = fileIndex;
            lutSourceItem.Source = FingerprintSource::Mapping;
            lutSourceItem.FileBasePath = fingerprintSearchPath_;

            auto fileInfo = QFileInfo(filePathName);
            auto fileName = fileInfo.absoluteFilePath().mid(fingerprintSearchPath_.length());

            if (fileInfo.exists() == false)
            {
                std::cout << "Warning! Fingerprint was indexed but not exists at the moment." << std::endl;
                mustRebuildIndex_ = true;

                return;
            }

            lutSourceItem.FilePathName = fileName;
            lutSourceItem.FingerprintTimestamp = fileInfo.fileTime(QFile::FileModificationTime);

            fingerprintsMapped_[fileName] = lutSourceItem;

            if (fileIndex > maxFingerprintIndex_)
            {
                maxFingerprintIndex_ = fileIndex;
            }
        }

        if (fingerprintsMapped_.size() != static_cast<size_t>(mappedArray.size()))
        {
            std::cout << "Unable to read fingerprint mapping file correctly. Forced rebuild." << std::endl;
            mustRebuildIndex_ = true;
            return;
        }
    }

    void EnumerateFingerprints(bool isRecursive, QStringList& targetFileList)
    {
        auto iteratorFlags = isRecursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags;

        QDirIterator it(fingerprintSearchPath_, QStringList() << "*.fgp", QDir::Files, iteratorFlags);

        while (it.hasNext())
        {
            targetFileList.push_back(QFileInfo(it.next()).absoluteFilePath());
        }
    }
};

} // namespace dePhonica::Core

#endif // FINGERPRINTENUMERATOR_H
