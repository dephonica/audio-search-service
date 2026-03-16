/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef MUSICEXCEPTION_H
#define MUSICEXCEPTION_H

#include <exception>
#include <string>

namespace dePhonica {

struct MusicException : public std::exception
{
private:
    std::string message_;

public:
    MusicException(const std::string& message)
        : std::exception()
        , message_(message.c_str())
    {
    }

    MusicException(const char* message)
        : std::exception()
        , message_(message)
    {
    }

    const char* what() const throw() { return message_.c_str(); }
};

} // namespace dePhonica

#endif // MUSICEXCEPTION_H
