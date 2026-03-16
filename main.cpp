/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#include <QCommandLineParser>
#include <QCoreApplication>

#include "API/ApiInstance.h"
#include "CoreInstance.h"

using namespace dePhonica::Core;
using namespace dePhonica::Core::Api;

int main(int argc, char* argv[])
{
    QCoreApplication a(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription("Audio Search Service");

    parser.addHelpOption();

    parser.addPositionalArgument("Fingerprints Path", QCoreApplication::translate("main", "path for recursive fingerprints load"));

    QCommandLineOption hashesDirectoryOption(QStringList() << "j"
                                                            << "hash-directory",
                                              QCoreApplication::translate("main", "path to lookup and store fingerprint hashes"),
                                              QCoreApplication::translate("main", "directory"));
    parser.addOption(hashesDirectoryOption);

    QCommandLineOption sessionDirectoryOption(QStringList() << "l"
                                                            << "session-log-directory",
                                              QCoreApplication::translate("main", "path to store session text log and audio data"),
                                              QCoreApplication::translate("main", "directory"));
    parser.addOption(sessionDirectoryOption);

    QCommandLineOption alwaysStoreOption(QStringList() << "a"
                                                       << "always-store",
                                         QCoreApplication::translate("main", "forced session logging"));
    parser.addOption(alwaysStoreOption);

    QCommandLineOption listenPortOption(QStringList() << "p"
                                                      << "listen-port",
                                        QCoreApplication::translate("main", "override default listening port for JSON API server (default: 58091)"),
                                        QCoreApplication::translate("main", "port number"));
    parser.addOption(listenPortOption);

    parser.process(a);

    // Handle arguments parsed
    const QStringList args = parser.positionalArguments();

    if (args.length() < 1)
    {
        parser.showHelp();
        return 0;
    }

    auto fingerprintsPath = args[0];
    std::cout << "Using fingerprints path: " << fingerprintsPath.toStdString() << std::endl;

    auto hashLookupDirectory = parser.isSet(hashesDirectoryOption) ? parser.value(hashesDirectoryOption) : "";

    auto sessionLogPath = parser.value(sessionDirectoryOption);
    auto alwaysStore = parser.isSet(alwaysStoreOption) && parser.isSet(sessionDirectoryOption);

    uint16_t listenPort = parser.isSet(listenPortOption) ? parser.value(listenPortOption).toInt() : 58091;

    CoreInstance coreInstance(fingerprintsPath, hashLookupDirectory, sessionLogPath, alwaysStore);
    coreInstance.LoadFingerprints(6);

    ApiInstance apiInstance("/v1/", listenPort, coreInstance);
    apiInstance.Start();

    return a.exec();
}
