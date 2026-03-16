/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <QUuid>

#include "ChannelGuid.h"

namespace dePhonica {
namespace Channels {

class ChannelPairGuid
{
private:
    ChannelGuid inputChannel_, outputChannel_;

public:
    ChannelGuid InputChannel()
    {
        return inputChannel_;
    }

    ChannelGuid OutputChannel()
    {
        return outputChannel_;
    }

    static ChannelPairGuid Empty()
    {
        return ChannelPairGuid(ChannelGuid::Empty(), ChannelGuid::Empty());
    }

    ChannelPairGuid(const ChannelPairGuid& channelPairGuid);
    ChannelPairGuid(const ChannelGuid& inputChannel, const ChannelGuid& outputChannel);

    bool operator==(const ChannelPairGuid& compareTo) const
    {
        return inputChannel_ == compareTo.inputChannel_ &&
                outputChannel_ == compareTo.outputChannel_;
    }

    bool operator!=(const ChannelPairGuid& compareTo) const
    {
        return !(*this == compareTo);
    }

    QString toString() const
    {
        return inputChannel_.toString() + outputChannel_.toString();
    }
};

} // Channels
} // dePhonica
