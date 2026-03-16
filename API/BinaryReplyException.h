/****
  This file is part of Audio Search Service

  Copyright 2021 Max Klimenko <info@dephonica.com> for dePhonica sound labs.

  NOTICE:  All information contained herein is, and remains the property of dePhonica sound labs
           and its contragents mentioned in related agreements, if any.
****/

#ifndef BINARYREPLYEXCEPTION_H
#define BINARYREPLYEXCEPTION_H

#include <exception>

#include <QByteArray>

class BinaryReplyException : public std::exception
{
private:
    const QByteArray binaryContainer_;

public:
    BinaryReplyException(const BinaryReplyException& source)
        : binaryContainer_(source.BinaryData())
    {
    }

    BinaryReplyException(const QByteArray& binaryData)
        : binaryContainer_(binaryData)
    {
    }

    const char* what() const throw() { return "Binary reply exception"; }

    const QByteArray BinaryData() const
    {
        return binaryContainer_;
    }
};

#endif // BINARYREPLYEXCEPTION_H
