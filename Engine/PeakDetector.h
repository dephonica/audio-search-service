/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <vector>
#include <algorithm>

#include "Configuration.h"
#include "MusicSettings.h"
#include "PeakDescription.h"
#include "Surface2dDirect.h"

namespace dePhonica::MusicSearch
{
	class PeakDetector
	{
	private:
		MusicSettings settings_;

		std::vector<PCMTYPE> peakFilterValue_;
		std::vector<PCMTYPE> razorsCollectionInDb_;

		std::vector<PeakDescription> peaksCollection_;

        double decayValue_;

	public:
		PeakDetector(const MusicSettings& musicSettings)
			: settings_(musicSettings)
            , decayValue_(settings_.SliceDurationSeconds * settings_.GravitationDbPerSec)
		{
		}

		~PeakDetector() 
		{
		}

		const std::vector<PeakDescription>& PeaksCollection()
		{
			return peaksCollection_;
		}

		void Push(const Surface2dDirect& audioSurface)
		{
			peaksCollection_.clear();

			auto& surfacePoints = audioSurface.Points();

            if (surfacePoints.size() == 0)
            {
                throw MusicException("Invalid AudioSurface supplied to PeakDetector - no point vectors were found");
            }

			size_t pointsPerChunk = surfacePoints[0].size();

            peakFilterValue_.assign(pointsPerChunk, 0);
            razorsCollectionInDb_.resize(pointsPerChunk);

			for (size_t n = 0; n < pointsPerChunk; n++)
            {
                double avgElement = 0;

                for (size_t m = 0; m < surfacePoints.size(); m++)
                {
                    avgElement += surfacePoints[m][n];
                }

                avgElement /= surfacePoints.size();

                razorsCollectionInDb_[n] = LogConversions::ValueToDecibels(LogConversions::DecibelsToValue(avgElement) * 2);
			}

			size_t chunksCount = surfacePoints.size();

			for (size_t n = 0; n < chunksCount; n++)
			{
				ApplyRazors(n, surfacePoints[n]);
			}
		}

		void ApplyRazors(size_t chunkIndex, const std::vector<PCMTYPE>& bandMagnitudesInDb)
		{
            size_t pointsPerChunk = razorsCollectionInDb_.size();

            std::vector<double> gravitationPotential(pointsPerChunk);

			std::vector<PeakDescription> chunkPeaks;

            const double filterValue = 1.14;

			for (size_t n = 0; n < razorsCollectionInDb_.size(); n++)
			{
				if (peakFilterValue_[n] >= 0)
				{
					peakFilterValue_[n] = bandMagnitudesInDb[n];
				}
				
				peakFilterValue_[n] = filterValue * bandMagnitudesInDb[n] + (1.0 - filterValue) * peakFilterValue_[n];
				auto currentMagnitudeInDb = peakFilterValue_[n];

				if (razorsCollectionInDb_[n] > currentMagnitudeInDb)
				{
					continue;
				}

                gravitationPotential[n] = currentMagnitudeInDb - razorsCollectionInDb_[n];

                if (n < pointsPerChunk - 1)
                {
                    gravitationPotential[n + 1] = gravitationPotential[n] * 0.9;
                }

                if (n < pointsPerChunk - 2)
                {
                    gravitationPotential[n + 2] = gravitationPotential[n] * 0.8;
                }

                float peakCutoffDb = currentMagnitudeInDb - razorsCollectionInDb_[n];

                if (peakCutoffDb >= settings_.PeakCutoffThresholdDb)
				{
                    chunkPeaks.emplace_back(chunkIndex, n, peakCutoffDb);
				}
			}

            for (size_t n = 0; n < pointsPerChunk; n++)
            {
                if (std::abs(gravitationPotential[n]) < std::numeric_limits<double>::epsilon())
                {
                    if (razorsCollectionInDb_[n] > -200)
                    {
                        razorsCollectionInDb_[n] -= decayValue_;
                    }
                }
                else
                {
                    razorsCollectionInDb_[n] += gravitationPotential[n];
                }
            }

			std::sort(chunkPeaks.begin(), chunkPeaks.end(), [](const auto& magnitudeOne, const auto& magnitudeTwo)
			{ 
				return magnitudeTwo.PeakCutoffDb < magnitudeOne.PeakCutoffDb;
			});

			for (size_t t = 0; t < settings_.MaxPeaksPerChunk && t < chunkPeaks.size(); t++)
			{
                peaksCollection_.push_back(chunkPeaks[t]);
			}
		}
	};
}
