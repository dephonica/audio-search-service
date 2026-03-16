/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <iostream>
#include <vector>
#include <algorithm>

#include <QDebug>
#include <QBasicMutex>
#include <QMutexLocker>

#include "Buffers/BaseBuffer.h"
#include "Async/Primitives/ThreadSafeLong.h"

using namespace dePhonica::Async::Primitives;

namespace dePhonica {
namespace Buffers {

const size_t InitialSlidingBufferSize = 65536 * 2;

template<typename T>
class SlidingBuffer : public BaseBuffer<T>
{
public:
    SlidingBuffer(QString name, size_t bufferSize = InitialSlidingBufferSize, bool isCanGrow = false)
        : lock_(QMutex::Recursive)
        , storeBuffer_(bufferSize)
        , isCanGrow_(isCanGrow)
    {
        SlidingBuffer<T>::name_ = name;
        Flush();
    }

    void Flush()
    {
        QMutexLocker locker(&lock_);

        positionLow_ = positionHigh_ = 0;
        dataStored_.Value(0);
    }

    size_t LimitBufferSize()
    {
        return limitBufferSize_;
    }

    void LimitBufferSize(size_t bufferSize)
    {
        limitBufferSize_ = bufferSize;

        Flush();
        UpsizeBuffer(bufferSize);
    }

    void Clear()
    {
        QMutexLocker locker(lock_);
        storeBuffer_.assign(storeBuffer_.size(), 0);
    }

    void Push(IAudioBuffer<T>& sourceBuffer) override
    {
        Push(sourceBuffer.BufferDataConst(), 0, sourceBuffer.DataLengthSamples(), sourceBuffer.LastTimestamp());
    }

    void Push(const std::vector<T>& sourceBuffer, size_t offset, size_t lengthSamples, QDateTime lastTimestamp = QDateTime()) override
    {
        QMutexLocker locker(&lock_);

        SlidingBuffer<T>::LastTimestamp(lastTimestamp);

        if (lengthSamples > storeBuffer_.size())
        {
            if (isCanGrow_)
            {
                UpsizeBuffer(lengthSamples);
            }
            else
            {
                qInfo() << "Sliding buffer push overflow";
                return;
            }
        }

        size_t storeTop = storeBuffer_.size();

        if (lengthSamples > FreeSpace())
        {
            if (storeTop >= LimitBufferSize() && LimitBufferSize() != 0)
            {
                isCanGrow_ = false;
            }

            if (isCanGrow_ == false)
            {
                // Move low pointer up to free enough space for incoming data
                size_t moveLength = lengthSamples - FreeSpace() + 1;

                positionLow_ += moveLength;
                if (positionLow_ >= storeTop) positionLow_ -= storeTop;
            }
            else
            {
                UpsizeBuffer();
                storeTop = storeBuffer_.size();
            }
        }

        if (storeTop - positionHigh_ >= lengthSamples)
        {
            std::copy(sourceBuffer.cbegin() + offset, sourceBuffer.cbegin() + offset + lengthSamples, storeBuffer_.begin() + positionHigh_);
            positionHigh_ += lengthSamples;
        }
        else
        {
            size_t firstChunkLength = storeTop - positionHigh_;
            std::copy(sourceBuffer.cbegin() + offset, sourceBuffer.cbegin() + offset + firstChunkLength, storeBuffer_.begin() + positionHigh_);

            size_t secondChunkLength = lengthSamples - firstChunkLength;
            std::copy(sourceBuffer.cbegin() + offset + firstChunkLength,
                      sourceBuffer.cbegin() + offset + firstChunkLength + secondChunkLength,
                      storeBuffer_.begin());

            positionHigh_ = secondChunkLength;
        }

        dataStored_.Value(dataStored_.Value() + lengthSamples);

        if (LimitBufferSize() > 0)
        {
            dataStored_.Value(std::min(static_cast<size_t>(dataStored_.Value()), LimitBufferSize()));
        }
    }

    void Pop(std::vector<T>& targetBuffer, size_t offset, size_t popSamplesCount, QDateTime* lastTimestamp = nullptr) override
    {
        PopInternal(targetBuffer, offset, popSamplesCount, false, lastTimestamp);
    }

    void PurseToTimestamp(const QDateTime& timestamp)
    {
        if (SlidingBuffer<T>::SampleRate() < 1 ||
                SlidingBuffer<T>::Channels() < 1)
        {
            qInfo() << "Unable to execute PurgeToTimestamp with invalid SampleRate or Channels number";
            return;
        }

        double mustRemainSeconds = timestamp.msecsTo(SlidingBuffer<T>::LastTimestamp()) / 1000.0;

        if (mustRemainSeconds <= 0)
        {
            mustRemainSeconds = 0;
        }

        size_t mustRemainSamples = mustRemainSamples * SlidingBuffer<T>::SampleRate() * SlidingBuffer<T>::Channels() / 1000;

        if (mustRemainSeconds >= SlidingBuffer<T>::DataLengthSamples())
        {
            return;
        }

        size_t purgeSamples = SlidingBuffer<T>::DataLengthSamples() - mustRemainSamples;

        Purge(purgeSamples);
    }

    void Purge(size_t samplesCount)
    {
        std::vector<T> nullVector;
        PopInternal(nullVector, 0, samplesCount, true, nullptr);
    }

    int RewindForward(int samplesCount)
    {
        QMutexLocker locker(lock_);

        if (samplesCount >= 0)
        {
            // Rewind
            size_t canRewindUpTo = positionLow_ + storeBuffer_.size() - positionHigh_;
            size_t willRewindTo = std::min(static_cast<size_t>(samplesCount), canRewindUpTo - 1);

            positionLow_ -= willRewindTo;
            if (positionLow_ < 0)
            {
                positionLow_ += storeBuffer_.size();
            }

            dataStored_.Value(dataStored_.Value() + willRewindTo);

            return willRewindTo;
        }

        // Forward
        samplesCount = -samplesCount;

        size_t willForwardTo = std::min((SlidingBuffer<T>::DataLengthSamples() * 2) / 3, static_cast<size_t>(samplesCount));
        positionLow_ += willForwardTo;

        if (positionLow_ >= storeBuffer_.size())
        {
            positionLow_ -= storeBuffer_.size();
        }

        dataStored_.Value(dataStored_.Value() - willForwardTo);

        return -willForwardTo;
    }

    size_t FreeSpace()
    {
        QMutexLocker locker(&lock_);
        return storeBuffer_.size() - dataStored_.Value();
    }

    size_t DataLengthSamples() override
    {
        QMutexLocker locker(&lock_);
        return dataStored_.Value();
    }

    std::vector<T>& BufferData() override
    {
        qWarning() << "Unable to get buffer data of sliding buffer";
        nullBuffer_.clear();
        return nullBuffer_;
    }

    const std::vector<T>& BufferDataConst() const override
    {
        qWarning() << "Unable to get const buffer data of sliding buffer";
        return nullBuffer_;
    }

    void Ensure(size_t) override
    {
        qWarning() << "Unable to call Ensure for sliding buffer";
    }

private:
    QMutex lock_;

    std::vector<T> storeBuffer_, nullBuffer_;
    size_t positionLow_, positionHigh_;
    ThreadSafeLong dataStored_;

    bool isCanGrow_;
    size_t limitBufferSize_;

    void UpsizeBuffer(int newSize = -1)
    {
        size_t newBufferSize = newSize > 0 ? newSize : storeBuffer_.size() * 2;

        std::vector<T> newBuffer(newBufferSize);

        size_t amountOfData = DataLengthSamples();

        if (amountOfData > newBufferSize)
        {
            Purge(amountOfData - newBufferSize);
            amountOfData = newBufferSize;
        }

        Pop(newBuffer, 0, amountOfData);

        storeBuffer_.assign(newBuffer.begin(), newBuffer.end());

        positionLow_ = 0;
        positionHigh_ = amountOfData;
        dataStored_.Value(amountOfData);
    }

    void PopInternal(std::vector<T>& buffer, size_t offset, size_t length, bool purge, QDateTime* lastTimestamp)
    {
        QMutexLocker locker(&lock_);

        if (lastTimestamp != nullptr)
        {
            *lastTimestamp = SlidingBuffer<T>::FirstTimestamp().addMSecs(BaseBuffer<T>::SamplesToSeconds(length));
        }

        size_t copyLength = length;
        size_t remainingLength = 0;

        if (copyLength > DataLengthSamples())
        {
            copyLength = DataLengthSamples();
            remainingLength = length - copyLength;
        }

        size_t storageTop = storeBuffer_.size();

        if (storageTop - positionLow_ >= copyLength)
        {
            if (purge == false)
            {
                std::copy(storeBuffer_.begin() + positionLow_, storeBuffer_.begin() + positionLow_ + copyLength, buffer.begin() + offset);
            }

            positionLow_ += copyLength;
        }
        else
        {
            size_t firstChunkLength = storageTop - positionLow_;

            if (purge == false)
            {
                std::copy(storeBuffer_.begin() + positionLow_,
                          storeBuffer_.begin() + positionLow_ + firstChunkLength,
                          buffer.begin() + offset);
            }

            size_t secondChunkLength = copyLength - firstChunkLength;
            if (purge == false)
            {
                std::copy(storeBuffer_.begin(), storeBuffer_.begin() + secondChunkLength, buffer.begin() + offset + firstChunkLength);
            }

            positionLow_ = secondChunkLength;
        }

        if (remainingLength > 0 && purge == false)
        {
            for (size_t n = 0, targetIndex = offset + copyLength; n < remainingLength; n++, targetIndex++)
            {
                buffer[targetIndex] = T();
            }
        }

        dataStored_.Value(dataStored_.Value() - copyLength);
    }
};

} // namespace Buffers
} // namespace dePhonica
