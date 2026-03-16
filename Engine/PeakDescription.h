/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef PEAKDESCRIPTION_H
#define PEAKDESCRIPTION_H

#include <inttypes.h>

namespace dePhonica::MusicSearch {

struct PeakDescription
{
    uint32_t ChunkIndex;
    uint32_t BandIndex;
    float PeakCutoffDb;

    PeakDescription()
    {
    }

    PeakDescription(const PeakDescription& source)
    {
        ChunkIndex = source.ChunkIndex;
        BandIndex = source.BandIndex;
        PeakCutoffDb = source.PeakCutoffDb;
    }

    PeakDescription(uint32_t chunkIndex, uint32_t bandIndex, float peakCutoffDb)
    {
        ChunkIndex = chunkIndex;
        BandIndex = bandIndex;
        PeakCutoffDb = peakCutoffDb;
    }
};

} // namespace dePhonica::MusicSearch

#endif // PEAKDESCRIPTION_H
