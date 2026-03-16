/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef LUTSOURCEINFO_H
#define LUTSOURCEINFO_H

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonObject>
#include <QString>

enum class FingerprintSource
{
    Mapping,
    Enumeration
};

struct LutSourceInfo
{
    int FileIndex;

    QString FileBasePath;
    QString FilePathName;

    int FileSize = 0;

    QDateTime FingerprintTimestamp;
    QString FingerprintFileMd5;

    int FileVersion = 0;

    bool IsValid = false;
    bool IsLoaded = false;
    bool IsHashed() const { return Source == FingerprintSource::Mapping; }

    uint32_t ChunksInFile;

    QString ErrorMessage;

    FingerprintSource Source;

    QJsonObject ToJson() const
    {
        return { { "md5", FingerprintFileMd5 },
                 { "file", FilePathName },
                 { "fileSize", FileSize },
                 { "errorMessage", ErrorMessage },
                 { "index", static_cast<int>(FileIndex) },
                 { "timestamp", static_cast<qint64>(FingerprintTimestamp.toSecsSinceEpoch()) },
                 { "version", FileVersion },
                 { "isValid", IsValid },
                 { "isLoaded", IsLoaded },
                 { "isHashed", IsHashed() },
                 { "chunksCount", static_cast<int>(ChunksInFile) } };
    }

    bool IsEmpty() const { return FileBasePath.isEmpty() && FilePathName.isEmpty(); };

    static LutSourceInfo Empty()
    {
        return LutSourceInfo();
    }
};

#endif // LUTSOURCEINFO_H
