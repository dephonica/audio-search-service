/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef DATABASEAPIMODEL_H
#define DATABASEAPIMODEL_H

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QQueue>
#include <QThread>
#include <QUrlQuery>

#include "cpp-httplib/httplib.h"

#include "API/Database/IncomingFingerprint.h"
#include "API/Database/RemoveFingerprintItem.h"
#include "CoreException.h"
#include "CoreInstance.h"

namespace dePhonica::Core::Api {

using namespace dePhonica::Core;
using namespace httplib;

class DatabaseApiModel : public QThread
{
private:
    QMutex lock_;

    ICoreInstance& coreInstance_;

    std::vector<IncomingFingerprint> incomingFingerprints_;
    std::vector<RemoveFingerprintItem> removeFingerprints_;

public:
    DatabaseApiModel(ICoreInstance& coreInstance)
        : coreInstance_(coreInstance)
    {
        start();
    }

    ~DatabaseApiModel() { quit(); }

    QJsonObject GetDatabaseInfo() const { return {}; }

    QJsonObject EnumerateFingerprints(const Request& request)
    {
        auto fromTimestamp = QDateTime::fromSecsSinceEpoch(0);
        auto toTimestamp = QDateTime::fromSecsSinceEpoch(3.154 * 10000000 * 100);

        int pageIndex = 0, perPage = 10000000;
        int fromId = 0;
        int toId = std::numeric_limits<int>::max();
        QString md5ref, fileName;

        if (request.has_param("fileName"))
        {
            fileName = QString(request.get_param_value("fileName").c_str());
        }

        if (request.has_param("fromTimestamp"))
        {
            fromTimestamp = QDateTime::fromSecsSinceEpoch(QString(request.get_param_value("fromTimestamp").c_str()).toULong());
        }

        if (request.has_param("toTimestamp"))
        {
            fromTimestamp = QDateTime::fromSecsSinceEpoch(QString(request.get_param_value("toTimestamp").c_str()).toULong());
        }

        if (request.has_param("fromId"))
        {
            fromId = QString(request.get_param_value("fromId").c_str()).toULong();
        }

        if (request.has_param("toId"))
        {
            toId = QString(request.get_param_value("toId").c_str()).toULong();
        }

        if (request.has_param("md5"))
        {
            md5ref = QString(request.get_param_value("md5").c_str());
        }

        if (request.has_param("page"))
        {
            pageIndex = QString(request.get_param_value("page").c_str()).toInt();
        }

        if (request.has_param("perPage"))
        {
            perPage = QString(request.get_param_value("perPage").c_str()).toInt();
        }

        auto lutSourceInfoMap = coreInstance_.ModifyFingerprintEnumerator().GetLutSourceInfoMap();

        QMutexLocker locker(&lock_);
        for (const auto& incomingFingerprint : incomingFingerprints_)
        {
            lutSourceInfoMap[incomingFingerprint.FileName] = incomingFingerprint.toLutSourceInfo();
        }

        QJsonArray jsonInfoArray;

        for (const auto& lutSourcePair : lutSourceInfoMap)
        {
            const auto& lutSourceInfoItem = lutSourcePair.second;
            if (lutSourceInfoItem.FingerprintTimestamp >= fromTimestamp && lutSourceInfoItem.FingerprintTimestamp <= toTimestamp &&
                lutSourceInfoItem.FileIndex >= fromId && lutSourceInfoItem.FileIndex <= toId)
            {
                if (md5ref.isEmpty() == false && md5ref != lutSourceInfoItem.FingerprintFileMd5)
                {
                    continue;
                }

                if (fileName.isEmpty() == false && lutSourceInfoItem.FilePathName.contains(fileName) == false)
                {
                    continue;
                }

                jsonInfoArray.push_back(lutSourceInfoItem.ToJson());
            }
        }

        QJsonArray jsonInfoResultArray;
        for (auto sourceIterator = jsonInfoArray.begin() + pageIndex * perPage; sourceIterator != jsonInfoArray.end(); ++sourceIterator)
        {
            if (jsonInfoResultArray.size() >= perPage)
            {
                break;
            }

            jsonInfoResultArray.push_back(*sourceIterator);
        }

        int totalPages = jsonInfoArray.size() / perPage;
        if (jsonInfoArray.size() % perPage != 0)
        {
            totalPages++;
        }

        return { { "totalTracks", static_cast<int>(lutSourceInfoMap.size()) },
                 { "filteredTracks", static_cast<int>(jsonInfoArray.size()) },
                 { "itemsPerPage", perPage },
                 { "totalPages", totalPages },
                 { "fingerprints", jsonInfoResultArray } };
    }

    QByteArray GetFingerprintData(const QString& fingerprintMd5)
    {
        auto lutSourceInfoMap = coreInstance_.ModifyFingerprintEnumerator().GetLutSourceInfoMap();

        for (const auto& lutSourcePair : lutSourceInfoMap)
        {
            const auto& lutSourceItem = lutSourcePair.second;

            if (lutSourceItem.FingerprintFileMd5 == fingerprintMd5)
            {
                auto filePathName = coreInstance_.GetFingerprintBasePath() + lutSourceItem.FilePathName;

                QFile inputFile(filePathName);
                inputFile.open(QFile::ReadOnly);

                if (inputFile.isOpen() == false)
                {
                    throw CoreException(QString("Unable to open fingerprint file '%1'").arg(filePathName));
                }

                return inputFile.readAll();
            }
        }

        throw CoreException(QString("Fingerprint with ID '%1' was not found").arg(fingerprintMd5));
    }

    QJsonObject AddFingerprint(const Request& request)
    {
        if (request.has_param("name") == false)
        {
            throw CoreException("Required query attribute 'name' was not found");
        }

        if (request.has_param("md5full") == false)
        {
            throw CoreException("Required query attribute 'md5full' was not found");
        }

        IncomingFingerprint incomingFingerprint;
        incomingFingerprint.BasePath = coreInstance_.GetFingerprintBasePath();
        incomingFingerprint.FileName = QUrl::fromPercentEncoding(QString(request.get_param_value("name").c_str()).toLocal8Bit());
        incomingFingerprint.BinaryDataMd5 = QString(request.get_param_value("md5full").c_str());
        incomingFingerprint.BinaryData = QByteArray(request.body.c_str(), request.body.size());

        if (QString(QCryptographicHash::hash(incomingFingerprint.BinaryData, QCryptographicHash::Md5).toHex()) !=
            incomingFingerprint.BinaryDataMd5)
        {
            throw CoreException("Incorrect MD5 hash supplied for incoming binary data");
        }

        auto lutSourceInfoMap = coreInstance_.ModifyFingerprintEnumerator().GetLutSourceInfoMap();

        for (const auto& lutSourcePair : lutSourceInfoMap)
        {
            if (lutSourcePair.second.FingerprintFileMd5 == incomingFingerprint.BinaryDataMd5 &&
                lutSourcePair.second.FilePathName.endsWith(incomingFingerprint.FileName))
            {
                throw CoreException("Fingerprint already exists in the database");
            }
        }

        QMutexLocker locker(&lock_);
        incomingFingerprints_.push_back(incomingFingerprint);

        return { { "result", "ok" },
                 { "incomingQueueIndex", static_cast<int>(incomingFingerprints_.size()) },
                 { "md5full", incomingFingerprint.BinaryDataMd5 } };
    }

    QJsonObject RemoveFingerprint(const Request& request)
    {
        int id = -1;
        QString md5ref, fileName;

        if (request.has_param("name"))
        {
            fileName = QString(request.get_param_value("name").c_str());
        }

        if (request.has_param("id"))
        {
            id = QString(request.get_param_value("id").c_str()).toULong();
        }

        if (request.has_param("md5"))
        {
            md5ref = QString(request.get_param_value("md5").c_str());
        }

        if (md5ref.isEmpty() && fileName.isEmpty() && id == -1)
        {
            throw CoreException("Fingerprint identifiers are not specified");
        }

        auto lutSourceInfoMap = coreInstance_.ModifyFingerprintEnumerator().GetLutSourceInfoMap();

        RemoveFingerprintItem removeFingerprint;

        for (const auto& lutSourcePair : lutSourceInfoMap)
        {
            const auto& lutSourceInfoItem = lutSourcePair.second;

            if ((fileName.size() == 0 || lutSourceInfoItem.FilePathName.contains(fileName)) &&
                (id == -1 || lutSourceInfoItem.FileIndex == id) &&
                (md5ref.size() == 0 || lutSourceInfoItem.FingerprintFileMd5 == md5ref))
            {
                removeFingerprint.Id = lutSourceInfoItem.FileIndex;
                removeFingerprint.FileName = lutSourceInfoItem.FilePathName;
                removeFingerprint.Md5Summ = lutSourceInfoItem.FingerprintFileMd5;
                break;
            }
        }

        if (removeFingerprint.IsEmpty())
        {
            throw CoreException("Fingerprint with identifiers specified is not found");
        }

        QMutexLocker locker(&lock_);
        removeFingerprints_.push_back(removeFingerprint);

        return { { "result", "ok" },
                 { "removeQueueIndex", static_cast<int>(removeFingerprints_.size()) },
                 { "md5full", removeFingerprint.Md5Summ } };
    }

protected:
    void run()
    {
        auto emptyFingerprintToAdd = IncomingFingerprint::Empty();
        auto emptyFingerprintToRemove = RemoveFingerprintItem::Empty();

        setPriority(Priority::LowPriority);

        while (QThread::currentThread()->isInterruptionRequested() == false)
        {
            QThread::msleep(1000);

            while (true)
            {
                lock_.lock();

                /* Get fingerpint to ADD */
                auto* fingerprintToAdd = &emptyFingerprintToAdd;

                for (auto& incomingFingerprint : incomingFingerprints_)
                {
                    if (incomingFingerprint.Status == IncomingFingerprintStatuses::Waiting)
                    {
                        fingerprintToAdd = &incomingFingerprint;
                        fingerprintToAdd->Status = IncomingFingerprintStatuses::Processing;
                        break;
                    }
                }

                /* Get fingerpint to REMOVE */
                auto* fingerprintToRemove = &emptyFingerprintToRemove;

                for (auto& removeFingerprintItem : removeFingerprints_)
                {
                    if (removeFingerprintItem.Status == RemoveFingerprintStatuses::Waiting)
                    {
                        fingerprintToRemove = &removeFingerprintItem;
                        fingerprintToRemove->Status = RemoveFingerprintStatuses::Processing;
                        break;
                    }
                }

                lock_.unlock();

                if (fingerprintToAdd->IsEmpty() &&
                    fingerprintToRemove->IsEmpty())
                {
                    break;
                }

                /* Process fingerpint to ADD */
                try
                {
                    ProcessIncomingFingerprint(fingerprintToAdd);
                }
                catch (CoreException& ex)
                {
                    lock_.lock();
                    fingerprintToAdd->Status = IncomingFingerprintStatuses::Error;
                    fingerprintToAdd->StatusMessage = ex.what();
                    lock_.unlock();
                }

                /* Process fingerpint to REMOVE */
                try
                {
                    ProcessRemoveFingerprint(fingerprintToRemove);
                }
                catch (CoreException& ex)
                {
                    lock_.lock();
                    fingerprintToRemove->Status = RemoveFingerprintStatuses::Error;
                    fingerprintToRemove->StatusMessage = ex.what();
                    lock_.unlock();
                }
            }
        }
    }

    void ProcessRemoveFingerprint(RemoveFingerprintItem* fingerprint)
    {
        std::cout << "> Hot unload fingerprint: " << fingerprint->FileName.toStdString() << std::endl;

        // REMOVE fingerprint file from disk
        RemoveFingerprintFile(*fingerprint);

        lock_.lock();
        removeFingerprints_.erase(std::remove(removeFingerprints_.begin(), removeFingerprints_.end(), *fingerprint),
                                    removeFingerprints_.end());
        lock_.unlock();
    }

    void RemoveFingerprintFile(const RemoveFingerprintItem& fingerprint)
    {
        QString filePathName = coreInstance_.GetFingerprintBasePath() + fingerprint.FileName;

        // 1. Remove file from disk
        QFile::remove(filePathName);

        // 2. Unload fingerprint data
        coreInstance_.HotUnloadFingerprints({ filePathName });

        // 3. Update hashed tracks list
        if (coreInstance_.ModifyFingerprintEnumerator().RemoveMappedFile(fingerprint.Md5Summ) == false)
        {
            throw CoreException("Unable to remove fingerprint mapping from a fingerprint enumerator");
        }
    }

    void ProcessIncomingFingerprint(IncomingFingerprint* fingerprint)
    {
        CheckConsistency(*fingerprint);
        auto filePathName = GenerateFilePathName(*fingerprint);
        StoreFingerprint(*fingerprint, filePathName);

        lock_.lock();
        fingerprint->Status = IncomingFingerprintStatuses::Stored;
        fingerprint->StatusMessage = QString("Stored to '%1'").arg(filePathName);
        lock_.unlock();

        std::cout << "> Hotload fingerprint: " << fingerprint->FileName.toStdString() << std::endl;

        coreInstance_.HotloadFingerprints({ filePathName });

        lock_.lock();
        incomingFingerprints_.erase(std::remove(incomingFingerprints_.begin(), incomingFingerprints_.end(), *fingerprint),
                                    incomingFingerprints_.end());
        lock_.unlock();
    }

    void CheckConsistency(const IncomingFingerprint& fingerprint) const
    {
        auto hashString = QString(QCryptographicHash::hash(fingerprint.BinaryData, QCryptographicHash::Md5).toHex());

        if (hashString != fingerprint.BinaryDataMd5)
        {
            throw CoreException("Unable to store incoming fingerprint - incorrect MD5 hash for incoming data");
        }
    }

    QString GenerateFilePathName(const IncomingFingerprint& fingerprint) const
    {
        auto fingerptintBasePath = coreInstance_.GetFingerprintBasePath();

        QString fingerprintPath;

        for (size_t n = 0; n < 9999; n++)
        {
            auto pathName = QString("%1%2").arg(fingerptintBasePath).arg(n, 4, 10, QChar('0'));

            QDir dir(pathName);

            if (dir.exists() == false)
            {
                if (!dir.mkpath(pathName))
                {
                    throw CoreException(QString("Unable to create new directory '%1' for incoming fingerprint").arg(pathName));
                }

                fingerprintPath = pathName;
                break;
            }

            if (dir.count() < 500)
            {
                fingerprintPath = pathName;
                break;
            }
        }

        if (fingerprintPath.isEmpty())
        {
            throw CoreException("Unable to generate pathname for incoming fingeprint");
        }

        auto fingerprintPathName = QString("%1/%2").arg(fingerprintPath).arg(fingerprint.FileName);

        if (QFile(fingerprintPathName).exists())
        {
            throw CoreException("Unable to generate pathname for incoming fingeprint - fingerprint file already exist");
        }

        return fingerprintPathName;
    }

    void StoreFingerprint(const IncomingFingerprint& fingerprint, const QString& filePathName) const
    {
        QFile outputFile(filePathName);
        outputFile.open(QFile::WriteOnly);

        if (outputFile.isOpen() == false)
        {
            throw CoreException(
                QString("Unable to store incoming fingerprint - can't open target file '%1' for writing").arg(filePathName));
        }

        if (outputFile.write(fingerprint.BinaryData) != fingerprint.BinaryData.size())
        {
            outputFile.close();
            outputFile.remove();

            throw CoreException("Unable to store incoming fingerprint - error while writing fingerprint data to disk");
        }
    }
};

} // namespace dePhonica::Core::Api

#endif // DATABASEAPIMODEL_H
