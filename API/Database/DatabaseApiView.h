/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef DATABASEAPIVIEW_H
#define DATABASEAPIVIEW_H

#include "cpp-httplib/httplib.h"

#include "CoreInstance.h"
#include "CoreException.h"
#include "API/IBaseApiView.h"
#include "API/BinaryReplyException.h"
#include "API/Database/DatabaseApiModel.h"

namespace dePhonica::Core::Api {

using namespace httplib;

using namespace dePhonica::Core;

class DatabaseApiView : public IBaseApiView
{
private:
    DatabaseApiModel databaseApiModel_;

public:
    DatabaseApiView(ICoreInstance& coreInstance)
        : databaseApiModel_(coreInstance)
    {
    }

    QString Name() override { return "DatabaseApiView"; }
    QStringList Endpoints() override { return { "database", "database/fingerprints", "database/fingerprints/<arg>" }; }

    HttpMethods MethodsImplemented() override { return HttpMethods::All; }

    QJsonObject Get(size_t pathIndex, const Request& request, const QStringList& arguments) override
    {
        if (pathIndex == 0)
        {
            return databaseApiModel_.GetDatabaseInfo();
        }

        if (pathIndex == 1)
        {
            return databaseApiModel_.EnumerateFingerprints(request);
        }

        if (pathIndex == 2)
        {
            throw BinaryReplyException(databaseApiModel_.GetFingerprintData(arguments[0]));
        }

        throw CoreException("Invalid GET request - malformed query path");
    }

    QJsonObject Post(size_t pathIndex, const Request& request, const QStringList&) override
    {
        if (pathIndex == 1)
        {
            return databaseApiModel_.AddFingerprint(request);
        }

        throw CoreException("Invalid POST request - malformed query path");
    }

    QJsonObject Put(size_t, const Request&, const QStringList&) override
    {
        throw CoreException("Invalid PUT request - unsupported");
    }

    QJsonObject Delete(size_t pathIndex, const Request& request, const QStringList&) override
    {
        if (pathIndex == 1)
        {
            return databaseApiModel_.RemoveFingerprint(request);
        }

        throw CoreException("Invalid DELETE request - malformed query path");
    }
};

} // namespace dePhonica::Core::Api

#endif // DATABASEAPIVIEW_H
