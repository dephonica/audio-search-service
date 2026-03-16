/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#pragma once

#include <vector>

#include "Configuration.h"
#include "MusicSettings.h"
#include "FftEngineFftw.h"
#include "WindowFunctions.h"
#include "Buffers/SingleBuffer.h"
#include "MusicException.h"
#include "LogConversions.h"

using namespace dePhonica::Dsp;
using namespace dePhonica::Math;
using namespace dePhonica::Buffers;

namespace dePhonica::MusicSearch
{
    class Surface2dDirect
    {
    private:
        double sampleRate_;
        std::vector<std::vector<PCMTYPE>> points_;

        MusicSettings settings_;

        FftEngine fftEngine_;

    public:
        Surface2dDirect(MusicSettings musicSettings)
            : settings_(musicSettings)
            , fftEngine_(musicSettings.FftSize)
        {
        }

        ~Surface2dDirect()
        {
        }

        double SampleRate()
        {
            return sampleRate_;
        }

        const std::vector<std::vector<PCMTYPE>>& Points() const
        {
            return points_;
        }

        void Push(BaseBuffer<PCMTYPE>& sourceAudio)
        {
            size_t chunksCount = static_cast<size_t>(sourceAudio.DataLengthSeconds() /
                static_cast<double>(settings_.SliceDurationSeconds - settings_.SliceOverlapSeconds));

            size_t samplesPerChunk = static_cast<size_t>(settings_.SliceDurationSeconds * sourceAudio.SampleRate());

            size_t samplesPerStep = static_cast<size_t>((settings_.SliceDurationSeconds - settings_.SliceOverlapSeconds) *
                sourceAudio.SampleRate());

            if (samplesPerChunk >= settings_.FftSize)
            {
                throw MusicException("Unable to generate audio fingerprint - chunk size in samples is overs the FFT size");
            }

            if (sourceAudio.Channels() != 1)
            {
                throw MusicException("Unable to generate audio fingerprint - only single channel input data is supported");
            }

            sampleRate_ = sourceAudio.SampleRate();

            points_.clear();
            points_.reserve(chunksCount);

            WindowFunctions windowFunction(settings_.WindowFunctionType, samplesPerChunk);

            SingleBuffer<PCMTYPE> processingBuffer("MusicSearch fingerprinter processing buffer", samplesPerChunk);

            processingBuffer.Setup(ChannelGuid::Empty(), ChannelGuid::Empty(), 0, sourceAudio.SampleRate(), sourceAudio.Channels());

            size_t samplePointer = 0;

            for (size_t n = 0; n < chunksCount; n++)
            {
                size_t samplesToCopy = std::min(sourceAudio.DataLengthSamples() - samplePointer, samplesPerChunk);

                processingBuffer.Copy(&sourceAudio.BufferDataConst().data()[samplePointer], samplesToCopy, sourceAudio.SampleRate());

                auto fftDataBuffer = ApplyFft(processingBuffer, windowFunction);
                points_.push_back(ExtractBandMagnitudes(fftDataBuffer));

                samplePointer += samplesPerStep;
            }
        }

        SingleBuffer<PCMTYPE> ApplyFft(SingleBuffer<PCMTYPE> processingBuffer, const WindowFunctions& windowFunction)
        {
            std::vector<std::complex<PCMTYPE>> complexData(settings_.FftSize / 2 + 1);

            windowFunction.Apply(processingBuffer.BufferData());

            fftEngine_.ExecuteR2C(processingBuffer.BufferDataConst(), complexData);

            SingleBuffer<PCMTYPE> resultBuffer("FFT result buffer", complexData.size());
            resultBuffer.DataLengthSamples(complexData.size());
            resultBuffer.Setup(ChannelGuid::Empty(), ChannelGuid::Empty(), 0, processingBuffer.SampleRate(), processingBuffer.Channels());

            auto scale = windowFunction.GetScale() / processingBuffer.DataLengthSamples();

            for (size_t n = 0; n < complexData.size(); n++)
            {
                resultBuffer.BufferData()[n] = std::abs(complexData[n]) * scale;
            }

            return resultBuffer;
        }

        std::vector<PCMTYPE> ExtractBandMagnitudes(SingleBuffer<PCMTYPE> frequencyDomainData)
        {
            std::vector<PCMTYPE> resultValues;

            double fftBandwidth = frequencyDomainData.SampleRate() / 2;
            size_t magnitudeItems = frequencyDomainData.DataLengthSamples() - 1;
            double hertzPerItem = fftBandwidth / magnitudeItems;

            size_t dataPointer = static_cast<size_t>(settings_.LowerFrequency / hertzPerItem);

            for (size_t freqIndex = 0; freqIndex < settings_.FrequencyPoints; freqIndex++, dataPointer++)
            {
                auto sourceValue = frequencyDomainData.BufferDataConst()[dataPointer];
                auto logValue = LogConversions::ValueToDecibels(sourceValue);

                resultValues.push_back(logValue);
            }

            return resultValues;
        }
    };
}
