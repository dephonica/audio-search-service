/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <QAtomicInteger>

namespace dePhonica::Async::Primitives {

class ThreadSafeBool
{
private:
    QAtomicInteger<bool> atomicInt_;

public:
    ThreadSafeBool(bool initialState = false) { Value(initialState); }

    bool Value() const { return atomicInt_; }

    void Value(bool value) { atomicInt_.store(value); }

    void Set() { Value(true); }

    void Reset() { Value(false); }

    bool IsTrue() const { return Value() == true; }

    bool IsFalse() const { return Value() == false; }

    operator bool() { return Value(); }

    void operator=(bool value) { Value(value); }
};

} // namespace dePhonica::Async::Primitives
