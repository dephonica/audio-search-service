/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef SESSIONAPIMODEL_H
#define SESSIONAPIMODEL_H

#include <map>
#include <memory>

#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QQueue>
#include <QUuid>

#include "API/Session/SessionModel.h"
#include "API/Session/SessionStatistics.h"
#include "CoreException.h"
#include "Interfaces/ICoreInstance.h"
#include "Configuration/Configuration.h"

#define SESSION_POOL_SIZE 32
#define MAX_SESSION_TTL_SECONDS 60
#define MAX_SESSION_INACTIVITY_SECONDS 10
#define REJECT_SEARCH_TIME_PER_SECOND_THRESHOLD_MS 3000

namespace dePhonica::Core::Api {

using namespace dePhonica::Core;
using namespace dePhonica::Core::Interfaces;

class SessionApiModel : public QThread
{
private:
    QMutex lock_;

    ICoreInstance& coreInstance_;

    std::vector<std::unique_ptr<SessionModel>> sessionPool_;

    // Configuration
    int sessionPoolSize_;
    int maxSessionTtlSeconds_;
    int maxSessionInactivitySeconds_;
    int rejectSearchTimePerSecondThresholdMs_;

public:
    SessionApiModel(ICoreInstance& coreInstance)
        : lock_(QMutex::Recursive)
        , coreInstance_(coreInstance)
    {
        sessionPoolSize_ = Configuration::instance().Get("sessionPoolSize", SESSION_POOL_SIZE);
        maxSessionTtlSeconds_ = Configuration::instance().Get("maxSessionTtlSeconds", MAX_SESSION_TTL_SECONDS);
        maxSessionInactivitySeconds_ = Configuration::instance().Get("maxSessionInactivitySeconds", MAX_SESSION_INACTIVITY_SECONDS);
        rejectSearchTimePerSecondThresholdMs_ = Configuration::instance().Get("rejectSearchTimePerSecondThresholdMs", REJECT_SEARCH_TIME_PER_SECOND_THRESHOLD_MS);

        start();
    }

    ~SessionApiModel()
    {
        requestInterruption();
        wait();
    }

    QJsonObject CreateSession(const QJsonObject& sessionInfo)
    {
        QMutexLocker locker(&lock_);

        if (sessionPool_.size() == 0)
        {
            if (coreInstance_.ModifyPeakStorage().IsFinalized() == false)
            {
                Log("New session rejected - database is not ready");
                return { { "message", "databaseNotReady" }, { "result", "rejected" } };
            }

            for (auto n = 0; n < sessionPoolSize_; n++)
            {
                sessionPool_.push_back(std::make_unique<SessionModel>(coreInstance_));
            }

            Log(QString("Sessions created in pool: %1").arg(sessionPool_.size()));
        }

        // Get stat for last sessions
        int averageSearchTimePerSecond = 0;
        int sessionsInAccount = 0;
        int freeSessions = 0;

        for (const auto& session : sessionPool_)
        {
            if (session->IsSessionFree() == false)
            {
                averageSearchTimePerSecond += session->GetSessionStatistics().SearchTimePerSecond;
                sessionsInAccount++;
            }
            else
            {
                freeSessions++;
            }
        }

        if (sessionsInAccount > 0)
        {
            averageSearchTimePerSecond /= sessionsInAccount;
        }

        if (averageSearchTimePerSecond < rejectSearchTimePerSecondThresholdMs_)
        {
            for (const auto& session : sessionPool_)
            {
                if (session->IsSessionFree())
                {
                    auto token = QUuid::createUuid().toString();

                    Log(QString("Create session with token: %1").arg(token));

                    session->InitializeSession(sessionInfo);
                    session->SetSessionToken(token);
                    session->IsSessionFree(false);

                    Log(QString("New session created with session token: %1, free sessions in a pool: %2 of %3")
                            .arg(token)
                            .arg(freeSessions - 1)
                            .arg(sessionPoolSize_));

                    return { { "token", token }, { "result", "ok" } };
                }
            }

            Log("New session rejected - no free sessions in a pool");
            return { { "message", "noFreeSessionAvailable" }, { "result", "rejected" } };
        }
        else
        {
            Log(QString("Session rejected, average search time per second: %1").arg(averageSearchTimePerSecond));

            return { { "averageSearchTimePerSecond", averageSearchTimePerSecond }, { "result", "rejected" } };
        }
    }

    QJsonObject DeleteSession(const QString sessionToken)
    {
        QMutexLocker locker(&lock_);

        for (const auto& session : sessionPool_)
        {
            if (session->IsSessionFree() == false &&
                session->GetSessionToken() == sessionToken)
            {
                session->Flush();
                session->IsSessionFree(true);
                session->SetSessionToken("");

                Log(QString("Session with token %1 at thread %2 has been queued to finalize. Free sessions %3 of %4")
                        .arg(sessionToken)
                        .arg(reinterpret_cast<uint64_t>(session->GetThreadId()), 0, 16)
                        .arg(GetFreeSessions())
                        .arg(sessionPoolSize_));

                return { { "result", "ok" } };
            }
        }

        throw CoreException("Unable to find session to remove - token was not found: " + sessionToken);
    }

    QJsonObject GetSessionInfo(const QString sessionToken, const bool isBlocking)
    {
        SessionModel* sessionModel = nullptr;

        {
            QMutexLocker locker(&lock_);

            for (const auto& session : sessionPool_)
            {
                if (session->IsSessionFree() == false &&
                    session->GetSessionToken() == sessionToken)
                {
                    sessionModel = session.get();
                }
            }
        }

        if (sessionModel != nullptr)
        {
            return sessionModel->GetInformation(isBlocking);
        }

        throw CoreException(QString("Unable to retrieve session information - token was not found: " + sessionToken));
    }

    QJsonObject AppendSessionSamples(const QString sessionToken, const QByteArray& samples)
    {
        QMutexLocker locker(&lock_);

        for (const auto& session : sessionPool_)
        {
            if (session->IsSessionFree() == false &&
                session->GetSessionToken() == sessionToken)
            {
                return session->PushSamples(samples);
            }
        }

        throw CoreException("Unable to push samples to the session - token was not found: " + sessionToken);
    }

protected:
    void run()
    {
        while (QThread::currentThread()->isInterruptionRequested() == false)
        {
            QThread::msleep(200);
            CleanupSessions();
        }

        Log("Session cleanup thread has finished");
    }

private:
    void CleanupSessions()
    {
        QMutexLocker locker(&lock_);

        auto currentTimestamp = QDateTime::currentDateTime();

        for (auto& session : sessionPool_)
        {
            if (session->IsSessionFree())
            {
                continue;
            }

            const auto sessionToken = session->GetSessionToken();

            if (session->IsProcessing() == false)
            {
                if (session->GetSessionStartupTime().secsTo(currentTimestamp) > maxSessionTtlSeconds_)
                {
                    session->Flush();
                    session->IsSessionFree(true);
                    session->SetSessionToken("");

                    Log(QString("Cleanup session %1 due to TTL timeout. Free sessions %2 of %3")
                            .arg(sessionToken)
                            .arg(GetFreeSessions())
                            .arg(sessionPoolSize_));

                    continue;
                }

                if (session->GetSessionActivityTime().secsTo(currentTimestamp) > maxSessionInactivitySeconds_)
                {
                    session->Flush();
                    session->IsSessionFree(true);
                    session->SetSessionToken("");

                    Log(QString("Cleanup session %1 due to inactivity timeout. Free sessions %2 of %3")
                            .arg(sessionToken)
                            .arg(GetFreeSessions())
                            .arg(sessionPoolSize_));

                    continue;
                }
            }
        }
    }

    void Log(QString message)
    {
        auto now = QDateTime::currentDateTime();

        auto console = qDebug();
        console.nospace();
        console.noquote();

        auto logLine = QString("[%1 +%2 msec] (%3) - %4").arg(now.toString()).arg('*').arg('*').arg(message);

        console << logLine;
    }

    int GetFreeSessions()
    {
        int freeSessions = 0;
        for (const auto& session : sessionPool_)
        {
            freeSessions += session->IsSessionFree() ? 1 : 0;
        }

        return freeSessions;
    }
};

} // namespace dePhonica::Core::Api

#endif // SESSIONAPIMODEL_H
