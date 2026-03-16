/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <QUuid>
#include <QString>
#include <QDateTime>

#include "Channels/ChannelGuid.h"

using namespace dePhonica::Channels;

namespace dePhonica {
namespace Buffers {

class IAudioBufferProto
{
public:
    virtual QUuid BufferUid() const = 0;
    virtual ChannelGuid OriginUid() const = 0;
    virtual ChannelGuid ChannelUid() const = 0;

    virtual QString Name() const = 0;

    virtual bool IsInterleaved() const = 0;
    virtual int Priority() const = 0;
    virtual float SampleRate() const = 0;
    virtual int Channels() const = 0;
    virtual size_t DataLengthSamples() = 0;
    virtual void DataLengthSamples(size_t samplesCount) = 0;

    virtual const QDateTime& LastTimestamp() const = 0;

    virtual void Setup(const ChannelGuid& originUid, const ChannelGuid& channelUid, int priority, float sampleRate, int channels, QDateTime lastTimestamp = QDateTime()) = 0;

    virtual void Inherit(const IAudioBufferProto& sourceBuffer) = 0;

    virtual ~IAudioBufferProto() = default;
};

} // Buffers
} // dePhonica
