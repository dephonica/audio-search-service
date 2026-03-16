/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef SESSIONFINGERPRINTWORKER_H
#define SESSIONFINGERPRINTWORKER_H

#include <memory>

#include <QThread>

#include "Configuration.h"
#include "Engine/Fingerprinter.h"

namespace dePhonica::Core::Api {

using namespace dePhonica::Core;
using namespace dePhonica::Buffers;
using namespace dePhonica::MusicSearch;

class SessionFingerprintWorker : public QThread
{    
private:
    SingleBuffer<PCMTYPE> processingBuffer_;
    Fingerprinter fingerprinter_;

    void run() override
    {
        fingerprinter_.Generate(processingBuffer_);
    }

public:
    SessionFingerprintWorker()
        : processingBuffer_("SessionFingerprintWorker buffer")
        , fingerprinter_(MusicSettings())
    {
    }

    void Run(SingleBuffer<PCMTYPE>& processingBuffer)
    {
        processingBuffer_.Copy(processingBuffer);
        start();
    }

    const std::vector<PeakDescription>& PeaksCollection() { return fingerprinter_.PeaksCollection(); }
};

}

#endif // SESSIONFINGERPRINTWORKER_H
