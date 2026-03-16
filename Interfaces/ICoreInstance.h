/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef ICOREINSTANCE_H
#define ICOREINSTANCE_H

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <inttypes.h>

#include <QString>

#include "Configuration.h"
#include "Buffers/SingleBuffer.h"
#include "Engine/LutResult.h"
#include "Engine/PeakDescription.h"
#include "Engine/InvertedIndex.h"
#include "Engine/PeakStorage.h"
#include "FingerprintEnumerator.h"

namespace dePhonica::Core::Interfaces {

using namespace dePhonica::MusicSearch;

class ICoreInstance
{
public:
    virtual ~ICoreInstance() = default;

    virtual FingerprintEnumerator& ModifyFingerprintEnumerator() = 0;

    virtual InvertedIndex& AccessInvertedIndex() = 0;
    virtual const PeakStorage& AccessPeakStorage() const = 0;

    virtual InvertedIndex& ModifyInvertedIndex() = 0;
    virtual PeakStorage& ModifyPeakStorage() = 0;

    virtual void HotloadFingerprints(const QStringList& filesToLoad) = 0;
    virtual void HotUnloadFingerprints(const QStringList& filesToLoad) = 0;

    virtual const QString& GetFingerprintBasePath() const = 0;
    virtual QString GetFileNameByIndex(size_t fileIndex) = 0;

    virtual const std::vector<LutResult> ComparePeaks(const std::unordered_map<uint16_t, std::vector<uint16_t>>& fragmentPeaksGrouped,
                                                      const std::vector<uint32_t>& toTrackIndexes) const = 0;


    virtual void DumpSessionData(dePhonica::Buffers::SingleBuffer<PCMTYPE>& sessionBuffer, QString logLines, bool areSessionDataStored) const = 0;

    virtual size_t GetPreSearchHistogrammBufferSize() const = 0;
};

} // namespace dePhonica::Core::Interfaces

#endif // ICOREINSTANCE_H
