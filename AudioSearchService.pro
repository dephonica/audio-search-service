QT -= gui
CONFIG += c++17 console
CONFIG -= app_bundle

QMAKE_CFLAGS+="-fsanitize=address -fno-omit-frame-pointer"
QMAKE_LFLAGS+="-fsanitize=address"

QMAKE_CFLAGS_RELEASE -= -O1
QMAKE_CFLAGS_RELEASE -= -O2
QMAKE_CFLAGS_RELEASE *= -O3

QMAKE_CXXFLAGS_RELEASE -= -O1
QMAKE_CXXFLAGS_RELEASE -= -O2
QMAKE_CXXFLAGS_RELEASE *= -O3 -ftree-vectorize -mavx

QMAKE_CXXFLAGS_DEBUG -= -O1
QMAKE_CXXFLAGS_DEBUG -= -O2
QMAKE_CXXFLAGS_DEBUG *= -O3 -ftree-vectorize -mavx

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
        API/ApiEngine.cpp \
        API/ApiInstance.cpp \
        API/BinaryReplyException.cpp \
        API/Database/DatabaseApiModel.cpp \
        API/Database/DatabaseApiView.cpp \
        API/Database/IncomingFingerprint.cpp \
        API/Database/RemoveFingerprintItem.cpp \
        API/Session/SessionApiModel.cpp \
        API/Session/SessionApiView.cpp \
        API/Session/SessionFingerprintGenerator.cpp \
        API/Session/SessionFingerprintWorker.cpp \
        API/Session/SessionModel.cpp \
        API/Session/SessionStatistics.cpp \
        API/Version/VersionApiModel.cpp \
        API/Version/VersionApiView.cpp \
        Async/Primitives/Singleton.cpp \
        Async/Primitives/ThreadSafeBool.cpp \
        Async/Primitives/ThreadSafeDouble.cpp \
        Async/Primitives/ThreadSafeLong.cpp \
        Buffers/BaseBuffer.cpp \
        Buffers/SingleBuffer.cpp \
        Buffers/SlidingBuffer.cpp \
        Channels/ChannelGuid.cpp \
        Channels/ChannelPairGuid.cpp \
        Configuration/Configuration.cpp \
        CoreInstance.cpp \
        Engine/FftEngineFftw.cpp \
        Engine/Fingerprinter.cpp \
        Engine/InvertedIndex.cpp \
        Engine/LutResult.cpp \
        Engine/PeakCompareWorker.cpp \
        Engine/PeakDescription.cpp \
        Engine/PeakDetector.cpp \
        Engine/PeakStorage.cpp \
        Engine/SearchHashesWorker.cpp \
        Engine/Surface2dDirect.cpp \
        Engine/WindowFunctions.cpp \
        FingerprintEnumerator.cpp \
        HotloadWatchdog.cpp \
        LutLoader.cpp \
        LutSourceInfo.cpp \
        Measurements/TimeMeasure.cpp \
        main.cpp

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

LIBS += -L$$PWD/_libs/ -lfftw3f

HEADERS += \
    API/ApiEngine.h \
    API/ApiInstance.h \
    API/BinaryReplyException.h \
    API/Database/DatabaseApiModel.h \
    API/Database/DatabaseApiView.h \
    API/Database/IncomingFingerprint.h \
    API/Database/RemoveFingerprintItem.h \
    API/IBaseApiView.h \
    API/Session/SessionApiModel.h \
    API/Session/SessionApiView.h \
    API/Session/SessionFingerprintGenerator.h \
    API/Session/SessionFingerprintWorker.h \
    API/Session/SessionModel.h \
    API/Session/SessionStatistics.h \
    API/Version/VersionApiModel.h \
    API/Version/VersionApiView.h \
    Async/Primitives/Singleton.h \
    Async/Primitives/ThreadSafeBool.h \
    Async/Primitives/ThreadSafeDouble.h \
    Async/Primitives/ThreadSafeLong.h \
    Buffers/BaseBuffer.h \
    Buffers/IAudioBuffer.h \
    Buffers/IAudioBufferProto.h \
    Buffers/SingleBuffer.h \
    Buffers/SlidingBuffer.h \
    Channels/ChannelGuid.h \
    Channels/ChannelPairGuid.h \
    Configuration/Configuration.h \
    CoreException.h \
    CoreInstance.h \
    Engine/FftEngineFftw.h \
    Engine/Fingerprinter.h \
    Engine/InvertedIndex.h \
    Engine/LogConversions.h \
    Engine/LutResult.h \
    Engine/MathDefines.h \
    Engine/MusicException.h \
    Engine/MusicSettings.h \
    Engine/PeakCompareWorker.h \
    Engine/PeakDescription.h \
    Engine/PeakDetector.h \
    Engine/PeakStorage.h \
    Engine/SearchHashesWorker.h \
    Engine/Surface2dDirect.h \
    Engine/WindowFunctionTypes.h \
    Engine/WindowFunctions.h \
    FingerprintEnumerator.h \
    HotloadWatchdog.h \
    Interfaces/ICoreInstance.h \
    LutLoader.h \
    LutSourceInfo.h \
    Measurements/TimeMeasure.h
