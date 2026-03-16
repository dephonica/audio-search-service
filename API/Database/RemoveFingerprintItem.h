/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef REMOVEFINGERPRINT_H
#define REMOVEFINGERPRINT_H

#include <QString>

enum class RemoveFingerprintStatuses
{
    Waiting,
    Processing,
    Removed,
    Error
};

struct RemoveFingerprintItem
{
    int Id;
    QString Md5Summ;
    QString FileName;

    RemoveFingerprintStatuses Status = RemoveFingerprintStatuses::Waiting;
    QString StatusMessage;

    RemoveFingerprintItem()
    {}

    static RemoveFingerprintItem Empty() { return RemoveFingerprintItem(); }

    bool IsEmpty() { return Md5Summ.size() == 0; }

    bool operator==(const RemoveFingerprintItem& target)
    {
        return target.Md5Summ == Md5Summ;
    }
};

#endif // REMOVEFINGERPRINT_H
