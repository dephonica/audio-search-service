/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef TIMEMEASURE_H
#define TIMEMEASURE_H

#include <iostream>

#include <QElapsedTimer>
#include <QString>

namespace dePhonica::Measure {

class TimeMeasure
{
private:
    QString name_;

    QElapsedTimer elapsedTimer_;

    ulong count_;
    ulong min_, max_, avg_;
    ulong previous_;

public:
    TimeMeasure(const QString& timerName)
        : name_(timerName)
        , count_(0)
        , min_(0xffffffffffffffff)
        , max_(0)
        , avg_(0)
        , previous_(0)
    {
        elapsedTimer_.start();
    }

    void Start() { previous_ = elapsedTimer_.nsecsElapsed(); }

    void Stop()
    {
        auto now = elapsedTimer_.nsecsElapsed();
        auto diff = now - previous_;

        previous_ = now;

        if (diff < min_)
        {
            min_ = diff;
        }

        if (diff > max_)
        {
            max_ = diff;
        }

        avg_ += diff;
        count_++;
    }

    void Log()
    {
        std::cout << QString("I MEASURE2001 Periods for %1: min %2 ms / max %3 ms / avg %4 ms for %5 iterations / total %6 ms")
                         .arg(name_)
                         .arg(min_ / 1000000.0)
                         .arg(max_ / 1000000.0)
                         .arg(avg_ / count_ / 1000000.0)
                         .arg(count_)
                         .arg(avg_ / 1000000.0)
                         .toStdString()
                  << std::endl;
    }
};

} // namespace dePhonica::Measure

#endif // TIMEMEASURE_H
