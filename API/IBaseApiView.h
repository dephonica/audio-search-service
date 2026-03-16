/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef BASEAPIVIEW_H
#define BASEAPIVIEW_H

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include "cpp-httplib/httplib.h"

using namespace httplib;

namespace dePhonica::Core::Api {

enum class HttpMethods {Get = 1, Post = 2, Put = 4, Delete = 8, All = 255};

class IBaseApiView
{
public:
    virtual QString Name() = 0;
    virtual QStringList Endpoints() = 0;

    virtual HttpMethods MethodsImplemented() = 0;

    virtual QJsonObject Get(size_t pathIndex, const Request& request, const QStringList& path) = 0;
    virtual QJsonObject Post(size_t pathIndex, const Request& request, const QStringList& path) = 0;
    virtual QJsonObject Put(size_t pathIndex, const Request& request, const QStringList& path) = 0;
    virtual QJsonObject Delete(size_t pathIndex, const Request& request, const QStringList& path) = 0;
};

} // namespace dePhonica::Core::Api

#endif // BASEAPIVIEW_H
