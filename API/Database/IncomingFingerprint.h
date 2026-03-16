/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef INCOMINGFINGERPRINT_H
#define INCOMINGFINGERPRINT_H

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include "LutSourceInfo.h"

namespace dePhonica::Core::Api {

enum class IncomingFingerprintStatuses
{
    Waiting,
    Processing,
    Stored,
    Loaded,
    Error
};

struct IncomingFingerprint
{
    QDateTime RegisterTimestamp = QDateTime::currentDateTime();

    QString BasePath;
    QString FileName;
    QString BinaryDataMd5;
    QByteArray BinaryData;

    IncomingFingerprintStatuses Status = IncomingFingerprintStatuses::Waiting;
    QString StatusMessage;

    IncomingFingerprint()
    {}

    IncomingFingerprint(const IncomingFingerprint& source)
        : BasePath(source.BasePath)
    {
        FileName = source.FileName;
        BinaryData = source.BinaryData;
        BinaryDataMd5 = source.BinaryDataMd5;
        Status = source.Status;
        StatusMessage = source.StatusMessage;
    }

    static IncomingFingerprint Empty() { return IncomingFingerprint(); }

    bool IsEmpty() { return BinaryData.size() == 0 && FileName.isEmpty() && BasePath.isEmpty(); }

    LutSourceInfo toLutSourceInfo() const
    {
        LutSourceInfo sourceInfo;

        sourceInfo.IsValid = false;
        sourceInfo.IsLoaded = false;
        sourceInfo.FileIndex = 0;
        sourceInfo.FileVersion = 0;
        sourceInfo.ChunksInFile = 0;
        sourceInfo.ErrorMessage = StatusMessage;
        sourceInfo.FileBasePath = BasePath;
        sourceInfo.FilePathName = FileName;
        sourceInfo.FingerprintFileMd5 = BinaryDataMd5;
        sourceInfo.FingerprintTimestamp = QDateTime::currentDateTime();
        sourceInfo.Source = FingerprintSource::Enumeration;

        return sourceInfo;
    }

    bool operator==(const IncomingFingerprint& target)
    {
        return target.BinaryDataMd5 == BinaryDataMd5;
    }
};

} // namespace dePhonica::Core::Api

#endif // INCOMINGFINGERPRINT_H
