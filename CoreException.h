/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef COREEXCEPTION_H
#define COREEXCEPTION_H

#include <exception>
#include <string>

#include <QString>

namespace dePhonica::Core {

struct CoreException : public std::exception
{
private:
    std::string message_;

public:
    CoreException(const QString& message)
        : std::exception()
        , message_(message.toStdString())
    {
    }

    CoreException(const char* message)
        : std::exception()
        , message_(message)
    {
    }

    const char* what() const throw() { return message_.c_str(); }
};

} // namespace dePhonica::Core

#endif // COREEXCEPTION_H
