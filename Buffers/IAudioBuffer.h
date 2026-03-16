/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <vector>
#include "IAudioBufferProto.h"

namespace dePhonica {
namespace Buffers {

template <typename T>
class IAudioBuffer : public IAudioBufferProto
{
public:
    virtual std::vector<T>& BufferData() = 0;
    virtual const std::vector<T>& BufferDataConst() const = 0;

    virtual void Ensure(size_t ensureSizeSamples) = 0;
    virtual void Push(IAudioBuffer<T>& inputBuffer) = 0;
    virtual void Push(const std::vector<T>& buffer, size_t offset, size_t length, QDateTime lastTimestamp = QDateTime()) = 0;

    virtual void Pop(std::vector<T>& targetBuffer, size_t offset, size_t popSamplesCount, QDateTime* lastTimestamp = nullptr) = 0;

    virtual ~IAudioBuffer() = default;
};

} // Buffers
} // dePhonica
