/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <QAtomicInteger>

namespace dePhonica::Async::Primitives {

class ThreadSafeLong
{
private:
    QAtomicInteger<qint64> atomicInt_;

public:
    ThreadSafeLong(qint64 initialValue = 0) { Value(initialValue); }

    qint64 Value() const { return atomicInt_; }

    void Value(qint64 value) { atomicInt_.store(value); }

    operator qint64()
    {
        return Value();
    }

    void operator = (qint64 value)
    {
        Value(value);
    }

    void operator += (qint64 value)
    {
        atomicInt_ += value;
    }

    void operator -= (qint64 value)
    {
        atomicInt_ -= value;
    }
};

} // namespace dePhonica::Async::Primitives
