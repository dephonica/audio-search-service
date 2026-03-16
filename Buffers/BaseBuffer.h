/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include "IAudioBuffer.h"

namespace dePhonica {
namespace Buffers {

template <typename T>
class BaseBuffer : public IAudioBuffer<T>
{
private:
    QUuid bufferUid_;
    ChannelGuid originUid_, channelUid_;
    int priority_;
    float sampleRate_;
    int channels_;
    bool isInterleaved_;
    size_t dataLengthSamples_;

protected:
    QString name_;
    QDateTime lastTimestamp_;

    void Channels(int channels)
    {
        channels_ = channels;
    }

    void SampleRate(float sampleRate)
    {
        sampleRate_ = sampleRate;
    }

public:
    BaseBuffer()
        : bufferUid_(QUuid::createUuid())
        , originUid_(ChannelGuid::Empty())
        , channelUid_(ChannelGuid::Empty())
        , priority_(0)
        , sampleRate_(0)
        , channels_(1)
        , isInterleaved_(true)
        , dataLengthSamples_(0)
    {
    }

    QString Name() const override
    {
        return name_;
    }

    QUuid BufferUid() const override
    {
        return bufferUid_;
    }

    ChannelGuid OriginUid() const override
    {
        return originUid_;
    }

    ChannelGuid ChannelUid() const override
    {
        return channelUid_;
    }

    int Priority() const override
    {
        return priority_;
    }

    float SampleRate() const override
    {
        return sampleRate_;
    }

    int Channels() const override
    {
        return channels_;
    }

    int SamplesPerChannel()
    {
        return channels_ > 0 ? dataLengthSamples_ / channels_ : 0;
    }

    bool IsInterleaved() const override
    {
        return isInterleaved_;
    }

    const QDateTime& LastTimestamp() const override
    {
        return lastTimestamp_;
    }

    void LastTimestamp(const QDateTime& lastTimestamp)
    {
        lastTimestamp_ = lastTimestamp;
    }

    size_t DataLengthSamples() override
    {
        return dataLengthSamples_;
    }

    void DataLengthSamples(size_t samplesCount) override
    {
        dataLengthSamples_ = samplesCount;
    }

    double SamplesToSeconds(size_t samplesCount)
    {
        if (sampleRate_ < std::numeric_limits<float>::min() ||
                channels_ < 1)
        {
            return 0;
        }

        return static_cast<double>(samplesCount) / sampleRate_ / channels_;
    }

    double DataLengthSeconds()
    {
        return SamplesToSeconds(DataLengthSamples());
    }

    QDateTime FirstTimestamp()
    {
        if (lastTimestamp_.isNull() ||
                sampleRate_ < std::numeric_limits<float>::min())
        {
            return lastTimestamp_;
        }

        QDateTime resultTime(lastTimestamp_);
        return resultTime.addMSecs(-DataLengthSeconds() * 1000.0);
    }

    void Setup(const ChannelGuid& originUid, const ChannelGuid& channelUid, int priority, float sampleRate, int channels, QDateTime lastTimestamp = QDateTime()) override
    {
        originUid_ = originUid;
        channelUid_ = channelUid;
        priority_ = priority;
        sampleRate_ = sampleRate;
        channels_ = channels;

        if (lastTimestamp.isNull() == false)
        {
            lastTimestamp_ = lastTimestamp;
        }
    }

    void SetupNull()
    {
        Setup(ChannelGuid::Empty(), ChannelGuid::Empty(), 0, 0, 0);
    }

    void Inherit(const IAudioBufferProto& sourceBuffer) override
    {
        Setup(sourceBuffer.OriginUid(), sourceBuffer.ChannelUid(), sourceBuffer.Priority(), sourceBuffer.SampleRate(), sourceBuffer.Channels(), sourceBuffer.LastTimestamp());
    }
};

} // Buffers
} // dePhonica
