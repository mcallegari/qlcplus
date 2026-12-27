/*
  Q Light Controller Plus
  androidcontent.h

  Copyright (c) Massimo Callegari

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef ANDROIDCONTENT_H
#define ANDROIDCONTENT_H

#include <QFile>
#include <QString>

/** @addtogroup engine Engine
 * @{
 */

/**
 * Low level access to the files selected in the Android system picker, which
 * are identified by a "content:" URI.
 *
 * QFile and QFileInfo support them only partially: Qt rebuilds the URI and
 * encodes some characters (e.g. the apostrophe and parentheses) differently
 * from Android, which then denies the access. Here URIs are used unchanged.
 *
 * Use the QLCFile methods instead, which handle regular paths too. This is
 * separate only to be built also in plugins, that don't link to the engine.
 */
namespace AndroidContent
{
    /** Return the name of the document at $uri, or an empty
     *  string if it doesn't exist or it is not accessible */
    QString displayName(const QString &uri);

    /** Open the document at $uri with $file */
    bool open(QFile &file, const QString &uri, QIODevice::OpenMode mode);

    /** Keep the read and write access to $uri across restarts */
    void persistAccess(const QString &uri);
}

/** @} */

#endif // ANDROIDCONTENT_H
