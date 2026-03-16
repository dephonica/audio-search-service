#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#include <QFile>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>

#include "Async/Primitives/Singleton.h"

class Configuration : public Singleton<Configuration>
{
private:
    QJsonObject jsonConfig_;
    QProcessEnvironment environment_;

public:
    Configuration(const QString& jsonConfigFileName = "AudioSearchService.config.json")
    {
        QFile file(jsonConfigFileName);

        if(!file.open(QFile::ReadOnly))
        {
            qDebug() << "Error: unable to open configuration file " << jsonConfigFileName;
            return;
        }

        QJsonDocument jsonDoc = QJsonDocument::fromJson(file.readAll());
        jsonConfig_ = jsonDoc.object();
    }

    QString Get(const QString& settingName, const QString& defaultValue = "")
    {
        if (environment_.contains(settingName))
        {
            return environment_.value(settingName, defaultValue);
        }

        if (jsonConfig_.contains(settingName) == false)
        {
            return defaultValue;
        }

        return jsonConfig_[settingName].toString();
    }

    int Get(const QString& settingName, const int defaultValue = -1)
    {
        if (environment_.contains(settingName))
        {
            return environment_.value(settingName, QString("%1").arg(defaultValue)).toInt();
        }

        if (jsonConfig_.contains(settingName) == false)
        {
            return defaultValue;
        }

        return jsonConfig_[settingName].toInt(defaultValue);
    }
};

#endif // CONFIGURATION_H
