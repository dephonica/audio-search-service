/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef SESSIONSTATISTICS_H
#define SESSIONSTATISTICS_H

namespace dePhonica::Core::Api {

class SessionStatistics
{
public:
    int TotalSessionTime;
    int SearchTimePerSecond;

    SessionStatistics() {}
};

} // namespace dePhonica::Core::Api

#endif // SESSIONSTATISTICS_H
