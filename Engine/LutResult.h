/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <inttypes.h>

namespace dePhonica::MusicSearch
{
    struct LutResult
	{
		uint32_t TrackIndex;
        uint32_t ChunkIndex;
        int32_t Catches;
/*
        LutResult()
        {
            TrackIndex = 0;
            ChunkIndex = 0;
            Catches = 0;
        }

        LutResult(const LutResult& source)
        {
            TrackIndex = source.TrackIndex;
            ChunkIndex = source.ChunkIndex;
            Catches = source.Catches;
        }

        LutResult(const uint32_t trackIndex, const uint32_t chunkIndex, const int32_t catches)
        {
            ChunkIndex = chunkIndex;
            TrackIndex = trackIndex;
            Catches = catches;
        }*/
	};
}

