/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef HOTLOADWATCHDOG_H
#define HOTLOADWATCHDOG_H

#include <QDateTime>
#include <QThread>

#include "Engine/InvertedIndex.h"
#include "Engine/PeakStorage.h"

#define FINALIZATION_TIMESPAN_SECONDS 5

namespace dePhonica::Core {

using namespace dePhonica::MusicSearch;

class HotloadWatchdog : public QThread
{
private:
    PeakStorage& peakStorage_;
    InvertedIndex& invertedIndex_;

    const QString hashSearchPath_;

public:
    HotloadWatchdog(PeakStorage& peakStorage, InvertedIndex& invertedIndex, const QString hashSearchPath)
        : peakStorage_(peakStorage)
        , invertedIndex_(invertedIndex)
        , hashSearchPath_(hashSearchPath)
    {
        start();
    }

    ~HotloadWatchdog() { quit(); }

protected:
    void run()
    {
        while (QThread::currentThread()->isInterruptionRequested() == false)
        {
            QThread::msleep(1000);

            try
            {
                int secondsToFinalizeStorage = -1;

                if (peakStorage_.GetLastModificationTimestamp().isNull() == false)
                {
                    if (peakStorage_.GetTracksCount() > 0)
                    {
                        auto secondsToFinalize = peakStorage_.GetLastModificationTimestamp().secsTo(QDateTime::currentDateTime());

                        if (secondsToFinalize >= FINALIZATION_TIMESPAN_SECONDS)
                        {
                            std::cout << "                                                                 \r";
                            peakStorage_.Finalize();
                            std::cout << "> Peak storage finalized" << std::endl;
                        }

                        if (secondsToFinalize > 1)
                        {
                            secondsToFinalizeStorage = secondsToFinalize;
                        }
                    } else
                    {
                        std::cout << "Empty peak storage detected - skipping finalization." << std::endl;
                    }
                }

                if (invertedIndex_.GetLastModificationTimestamp().isNull() == false)
                {
                    auto secondsToFinalize = invertedIndex_.GetLastModificationTimestamp().secsTo(QDateTime::currentDateTime());

                    if (secondsToFinalize >= FINALIZATION_TIMESPAN_SECONDS)
                    {
                        std::cout << "                                                                 \r";
                        invertedIndex_.Finalize();
                        invertedIndex_.SaveSnapshot(hashSearchPath_);
                        std::cout << std::endl << "> Inverted index finalized" << std::endl;
                    }

                    if (secondsToFinalize > secondsToFinalizeStorage)
                    {
                        secondsToFinalizeStorage = secondsToFinalize;
                    }
                }

                if (secondsToFinalizeStorage > 0 && secondsToFinalizeStorage < FINALIZATION_TIMESPAN_SECONDS)
                {
                    std::cout << "Seconds to storage and index finalization: " << (FINALIZATION_TIMESPAN_SECONDS - secondsToFinalizeStorage)
                              << "\r";
                }

                std::flush(std::cout);
            }
            catch (std::exception& ex)
            {
                std::cout << "Exception in hotload watchdog thread: " << ex.what() << std::endl;
            }
        }
    }
};

} // namespace dePhonica::Core

#endif // HOTLOADWATCHDOG_H
