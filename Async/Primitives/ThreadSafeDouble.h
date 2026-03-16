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
    QAtomicInteger<quint64> atomicInt_;

public:
    ThreadSafeLong(double initialValue = 0) { Value(initialValue); }

    double Value() const
    {
        quint64 uintValue = atomicInt_;
        double* doublePointer = reinterpret_cast<double*>(&uintValue);
        return *doublePointer;
    }

    void Value(double value)
    {
        quint64* int64Pointer = reinterpret_cast<quint64*>(&value);
        atomicInt_.store(*int64Pointer);
    }

    operator double() { return Value(); }

    void operator=(double value) { Value(value); }
};

} // namespace dePhonica::Async::Primitives
