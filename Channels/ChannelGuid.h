/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <QUuid>
#include <QString>
#include <QStringList>

namespace dePhonica {
namespace Channels {

const int ChannelIndexSerialLength = 5;

struct ChannelGuid
{
private:
    QUuid deviceGuid_;
    int channelIndex_;

public:
    QUuid DeviceGuid()
    {
        return deviceGuid_;
    }

    void DeviceGuid(QUuid deviceGuid)
    {
        deviceGuid_ = deviceGuid;
    }

    int ChannelIndex()
    {
        return channelIndex_;
    }

    void ChannelIndex(int channelIndex)
    {
        channelIndex_ = channelIndex;
    }

    static ChannelGuid Empty()
    {
        return ChannelGuid(QUuid(), -1);
    }

    static ChannelGuid Parse(const QString& source)
    {
        return ChannelGuid(source);
    }

    ChannelGuid(const QUuid& deviceGuid, int channelIndex)
    {
        deviceGuid_ = deviceGuid;
        channelIndex_ = channelIndex;
    }

    ChannelGuid(const QString& serialGuid)
    {
        auto serialItems = serialGuid.split('/');

        //deviceGuid_ = QUuid::fromString(serialItems[0]);
        channelIndex_ = serialItems[1].toInt();
    }

    bool operator==(const ChannelGuid& compareTo) const
    {
        return deviceGuid_ == compareTo.deviceGuid_ &&
                channelIndex_ == compareTo.channelIndex_;
    }

    bool operator!=(const ChannelGuid& compareTo) const
    {
        return !(*this == compareTo);
    }

    QString toString() const
    {
        return deviceGuid_.toString() + "/" + QString::number(channelIndex_);
    }
};

} // Channels
} // dePhonica
