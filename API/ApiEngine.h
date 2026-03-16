/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef APIENGINE2_H
#define APIENGINE2_H

#include <memory>
#include <vector>

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QString>
#include <QThread>

#include "cpp-httplib/httplib.h"

#include "BinaryReplyException.h"
#include "CoreException.h"
#include "IBaseApiView.h"

using namespace httplib;

namespace dePhonica::Core::Api {

class ApiEngine : public QThread
{
private:
    Server httpServer_;

    QString basePath_;

    quint16 listenPort_;

    QThread listenThread_;

public:
    ApiEngine(const QString& basePath, quint16 listenPort)
        : basePath_(basePath)
        , listenPort_(listenPort)
    {
        httpServer_.set_error_handler([](const auto&, auto& response) {
            if (response.status == 404)
            {
                auto format = "<p>Error Status: <span style='color:red;'>%d</span></p>";
                char buffer[BUFSIZ];
                snprintf(buffer, sizeof(buffer), format, response.status);
                response.set_content(buffer, "text/html");
            }
        });
    }

    ~ApiEngine() { currentThread()->terminate(); }

    void RouteHandler(
        size_t pathIndex, const QStringList& pathArguments, IBaseApiView& viewInstance, const Request& request, Response& response) const
    {
        auto requestMethod = QString(request.method.c_str()).toLower();

        QJsonObject resultJson;

        try
        {
            if (requestMethod == "get")
            {
                resultJson = viewInstance.Get(pathIndex, request, pathArguments);
            }
            else if (requestMethod == "post")
            {
                resultJson = viewInstance.Post(pathIndex, request, pathArguments);
            }
            else if (requestMethod == "put")
            {
                resultJson = viewInstance.Put(pathIndex, request, pathArguments);
            }
            else if (requestMethod == "delete")
            {
                resultJson = viewInstance.Delete(pathIndex, request, pathArguments);
            }
            else
            {
                auto errorMessage = QString("Unable to handle request method: '{0}' - no handler was registered")
                                        .arg(requestMethod.toUpper());
                response.set_content(errorMessage.toStdString(), "text/plain");
                response.status = 404;
            }
        }
        catch (BinaryReplyException& binaryException)
        {
            response.set_content(binaryException.BinaryData().data(), binaryException.BinaryData().size(), "application/octet-stream");
            response.status = 200;
            return;
        }
        catch (CoreException& ex)
        {
            resultJson = { { "result", "error" }, { "message", ex.what() }, { "source", "core" } };
        }
        catch (std::exception& stdException)
        {
            resultJson = { { "result", "error" }, { "message", stdException.what() }, { "source", "system" } };
        }

        auto statusCode = resultJson.contains("result") && resultJson["result"].toString() == "error" ? 400 : 200;

        QJsonDocument doc(resultJson);
        response.set_content(doc.toJson(QJsonDocument::Compact).toStdString(), "application/json");
        response.status = statusCode;
    }

    void AddEndpoint(IBaseApiView& viewInstance, const QString& overrideUriPath = "")
    {
        QStringList pathCollection(viewInstance.Endpoints());

        if (overrideUriPath.isEmpty() == false)
        {
            pathCollection.clear();
            pathCollection.append(overrideUriPath);
        }

        size_t pathIndex = 0;

        for (const auto& path : pathCollection)
        {
            size_t argCount = path.count("<arg>") + 1;
            const auto pathExpanded = QString(path).replace("<arg>", "((\\d|.|_|-|\\{|\\})+)");

            if (viewInstance.MethodsImplemented() == HttpMethods::Get || viewInstance.MethodsImplemented() == HttpMethods::All)
            {
                httpServer_.Get((basePath_ + pathExpanded).toStdString(),
                                [this, argCount, pathIndex, &viewInstance](const Request& request, Response& response) {
                                    QStringList pathArguments;
                                    for (auto i = 1u; i < request.matches.size() && i < argCount; i++)
                                    {
                                        auto matchValue = request.matches[i];
                                        pathArguments.push_back(QString(matchValue.str().c_str()));
                                    }

                                    RouteHandler(pathIndex, pathArguments, viewInstance, request, response);
                                });
            }

            if (viewInstance.MethodsImplemented() == HttpMethods::Post || viewInstance.MethodsImplemented() == HttpMethods::All)
            {
                httpServer_.Post((basePath_ + pathExpanded).toStdString(),
                                 [this, argCount, pathIndex, &viewInstance](const Request& request, Response& response) {
                                     QStringList pathArguments;
                                     for (auto i = 1u; i < request.matches.size() && i < argCount; i++)
                                     {
                                         auto matchValue = request.matches[i];
                                         pathArguments.push_back(QString(matchValue.str().c_str()));
                                     }

                                     RouteHandler(pathIndex, pathArguments, viewInstance, request, response);
                                 });
            }

            if (viewInstance.MethodsImplemented() == HttpMethods::Put || viewInstance.MethodsImplemented() == HttpMethods::All)
            {
                httpServer_.Put((basePath_ + pathExpanded).toStdString(),
                                [this, argCount, pathIndex, &viewInstance](const Request& request, Response& response) {
                                    QStringList pathArguments;
                                    for (auto i = 1u; i < request.matches.size() && i < argCount; i++)
                                    {
                                        auto matchValue = request.matches[i];
                                        pathArguments.push_back(QString(matchValue.str().c_str()));
                                    }

                                    RouteHandler(pathIndex, pathArguments, viewInstance, request, response);
                                });
            }

            if (viewInstance.MethodsImplemented() == HttpMethods::Delete || viewInstance.MethodsImplemented() == HttpMethods::All)
            {
                httpServer_.Delete((basePath_ + pathExpanded).toStdString(),
                                   [this, argCount, pathIndex, &viewInstance](const Request& request, Response& response) {
                                       QStringList pathArguments;
                                       for (auto i = 1u; i < request.matches.size() && i < argCount; i++)
                                       {
                                           auto matchValue = request.matches[i];
                                           pathArguments.push_back(QString(matchValue.str().c_str()));
                                       }

                                       RouteHandler(pathIndex, pathArguments, viewInstance, request, response);
                                   });
            }

            pathIndex++;
        }
    }

    void Listen() { start(); }

    void run() override
    {
        while (currentThread()->isInterruptionRequested() == false)
        {
            httpServer_.listen("0.0.0.0", listenPort_);
        }
    }

    static QJsonObject ToError(QString message) { return { { "result", "error" }, { "message", message } }; }

    template<typename T>
    static inline QJsonArray ToJsonArray(const std::vector<T>& elems)
    {
        QJsonArray a;
        std::transform(elems.begin(), elems.end(), std::back_inserter(a), [](const auto& v) { return static_cast<QJsonValue>(v); });
        return a;
    }

    template<typename T>
    static inline void FromJsonArray(const QJsonArray& sourceArray, std::vector<T>& targetVector)
    {
        targetVector.reserve(sourceArray.size());

        if (std::is_same<T, float>::value)
        {
            std::transform(sourceArray.begin(), sourceArray.end(), std::back_inserter(targetVector), [](const QJsonValue& v) {
                return static_cast<float>(v.toDouble());
            });
        }

        if (std::is_same<T, double>::value)
        {
            std::transform(sourceArray.begin(), sourceArray.end(), std::back_inserter(targetVector), [](const QJsonValue& v) {
                return v.toDouble();
            });
        }
    }

    static qint64 ArgumentToId(const QString& argument)
    {
        if (argument == "*")
        {
            return -1;
        }

        bool ok;
        qint64 id = argument.toLongLong(&ok);

        if (ok == false)
        {
            throw CoreException("Invalid request - the second path parameter in URI must be a cradle ID");
        }

        return id;
    }
};

} // namespace dePhonica::Core::Api

#endif // APIENGINE2_H
