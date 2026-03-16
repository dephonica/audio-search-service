/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <memory>
#include "BaseBuffer.h"

namespace dePhonica {
namespace Buffers {

const size_t DefaultBufferSampleRate = 48000;

template <typename T>
class SingleBuffer : public BaseBuffer<T>
{
public:
    std::vector<T>& BufferData() override
    {
        return bufferData_;
    }

    const std::vector<T>& BufferDataConst() const override
    {
        return bufferData_;
    }

    void InitializeBuffers(QString buffersName, std::vector<std::unique_ptr<SingleBuffer<T>>>& buffers, size_t buffersCount, size_t bufferSize = 0)
    {
        for (size_t n = 0; n < buffersCount; n++)
        {
            buffers.push_back(std::make_unique<SingleBuffer<T>>(buffersName, bufferSize));
        }
    }

    SingleBuffer(QString bufferName, int samplesPerBuffer = 0)
        : BaseBuffer<T>()
        , bufferData_(samplesPerBuffer)
    {
        BaseBuffer<T>::name_ = bufferName;
        SingleBuffer<T>::SetupNull();
    }

    void Ensure(size_t ensureSizeSamples) override
    {
        if (bufferData_.size() < ensureSizeSamples)
        {
            bufferData_.resize(ensureSizeSamples);
        }
    }

    void Push(const std::vector<uint8_t>& buffer, int offset, size_t bytesLength)
    {
        auto floatsToCopy = bytesLength / sizeof(float);
        Ensure(floatsToCopy);

        const float* sourceFloats = reinterpret_cast<const float*>(buffer.data() + offset);
        std::copy_n(sourceFloats, floatsToCopy, bufferData_.begin());

        SingleBuffer<T>::DataLengthSamples(floatsToCopy);
    }

    void Push(const std::vector<T>& sourceBuffer, size_t offset, size_t lengthSamples, QDateTime lastTimestamp = QDateTime()) override
    {
        Ensure(lengthSamples);
        SingleBuffer<T>::DataLengthSamples(lengthSamples);
        SingleBuffer<T>::lastTimestamp_ = lastTimestamp;

        std::copy_n(sourceBuffer.begin() + offset, lengthSamples, bufferData_.begin());
    }

    void Push(IAudioBuffer<T>& sourceBuffer) override
    {
        SingleBuffer<T>::Ensure(sourceBuffer.DataLengthSamples());

        SingleBuffer<T>::Inherit(sourceBuffer);
        SingleBuffer<T>::DataLengthSamples(sourceBuffer.DataLengthSamples());

        std::copy_n(sourceBuffer.BufferDataConst().begin(), sourceBuffer.DataLengthSamples(), bufferData_.begin());
    }

    void Pop(std::vector<T>& targetBuffer, size_t offset, size_t popSamplesCount, QDateTime* lastTimestamp = nullptr) override
    {
        if (lastTimestamp != nullptr)
        {
            *lastTimestamp = SingleBuffer<T>::LastTimestamp();
        }

        size_t samplesToCopy = std::min(popSamplesCount, SingleBuffer<T>::DataLengthSamples());
        std::copy_n(bufferData_.begin(), samplesToCopy, targetBuffer.begin() + offset);
    }

    void Clear()
    {
        bufferData_.assign(bufferData_.size(), T());
    }

    void ShiftLeft(int offsetSamples)
    {
        DataLengthSamples(SingleBuffer<T>::DataLengthSamples() - offsetSamples);
        std::copy_n(bufferData_.begin() + offsetSamples, SingleBuffer<T>::DataLengthSamples(), bufferData_.begin());
    }

    void ShiftRight(int offsetSamples)
    {
        Ensure(SingleBuffer<T>::DataLengthSamples() + offsetSamples);

        std::copy_n(bufferData_.begin(), SingleBuffer<T>::DataLengthSamples(), bufferData_.begin() + offsetSamples);
        std::copy_n(T(), offsetSamples, bufferData_.begin());

        DataLengthSamples(SingleBuffer<T>::DataLengthSamples() + offsetSamples);
    }

    void Copy(SingleBuffer<T>& sourceBuffer)
    {
        Ensure(sourceBuffer.DataLengthSamples());

        const auto& sourceData = sourceBuffer.BufferDataConst();

        std::copy(sourceData.cbegin(), sourceData.cbegin() + sourceBuffer.DataLengthSamples(), BufferData().begin());

        SingleBuffer<T>::Channels(sourceBuffer.Channels());
        SingleBuffer<T>::SampleRate(sourceBuffer.SampleRate());
        SingleBuffer<T>::DataLengthSamples(sourceBuffer.DataLengthSamples());
    }

    void Copy(const T* sourceData, int samplesCount, float sampleRate = DefaultBufferSampleRate, int channelsCount = 1)
    {
        Ensure(samplesCount);
        //bufferData_.clear();

        std::copy(sourceData, sourceData + samplesCount, bufferData_.begin());

        SingleBuffer<T>::Channels(channelsCount);
        SingleBuffer<T>::SampleRate(sampleRate);
        SingleBuffer<T>::DataLengthSamples(samplesCount);
    }

    void Mix(const SingleBuffer<T>& sourceBuffer)
    {
        size_t samplesToMix = std::min(SingleBuffer<T>::DataLengthSamples(), sourceBuffer.DataLengthSamples());

        const auto& sourceData = sourceBuffer.BufferDataConst();
        auto& targetData = BufferData();

        for (size_t n = 0; n < samplesToMix; n++)
        {
            targetData[n] += sourceData[n];
        }
    }

    void Invert()
    {
        auto& bufferSamples = BufferData();

        for (size_t n = 0; n < SingleBuffer<T>::DataLengthSamples(); n++)
        {
            bufferSamples[n] = -bufferSamples[n];
        }
    }

    void Amplify(float gain)
    {
        auto& samplesToAdjust = BufferData();
        size_t samplesCount = SingleBuffer<T>::DataLengthSamples();

        for (size_t n = 0; n < samplesCount; n++)
        {
            samplesToAdjust[n] *= gain;
        }
    }

private:
    std::vector<T> bufferData_;
};

} // Buffers
} // dePhonica
