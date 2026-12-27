/*
  Q Light Controller Plus
  androidcontent.cpp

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

#include <QtCore/qcoreapplication_platform.h>
#include <QCoreApplication>
#include <QJniObject>
#include <QDebug>

#include "androidcontent.h"

static QJniObject parseUri(const QString &uri)
{
    return QJniObject::callStaticObjectMethod("android/net/Uri", "parse",
                                              "(Ljava/lang/String;)Landroid/net/Uri;",
                                              QJniObject::fromString(uri).object<jstring>());
}

static QJniObject contentResolver()
{
    QJniObject context(QNativeInterface::QAndroidApplication::context());
    return context.callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");
}

QString AndroidContent::displayName(const QString &uri)
{
    QJniObject jUri = parseUri(uri);
    QJniObject resolver = contentResolver();
    if (jUri.isValid() == false || resolver.isValid() == false)
        return QString();

    const jobject null = nullptr;
    QJniObject cursor = resolver.callObjectMethod("query",
                            "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
                            "[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
                            jUri.object(), null, null, null, null);
    if (cursor.isValid() == false)
        return QString();

    QString name;
    const jint column = cursor.callMethod<jint>("getColumnIndex", "(Ljava/lang/String;)I",
                            QJniObject::fromString("_display_name").object<jstring>());
    if (column >= 0 && cursor.callMethod<jboolean>("moveToFirst"))
        name = cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", column).toString();
    cursor.callMethod<void>("close");

    return name;
}

bool AndroidContent::open(QFile &file, const QString &uri, QIODevice::OpenMode mode)
{
    QJniObject jUri = parseUri(uri);
    QJniObject resolver = contentResolver();
    if (jUri.isValid() == false || resolver.isValid() == false)
        return false;

    /* "w" alone doesn't truncate the file on recent Android versions */
    QString jMode("r");
    if (mode & QIODevice::WriteOnly)
        jMode = (mode & QIODevice::ReadOnly) ? "rw" : "wt";

    QJniObject descriptor = resolver.callObjectMethod("openFileDescriptor",
                                "(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;",
                                jUri.object(), QJniObject::fromString(jMode).object<jstring>());
    if (descriptor.isValid() == false)
    {
        qWarning() << "[AndroidContent] Unable to open" << uri << "with mode" << jMode;
        return false;
    }

    return file.open(descriptor.callMethod<jint>("detachFd"), mode, QFileDevice::AutoCloseHandle);
}

void AndroidContent::persistAccess(const QString &uri)
{
    QJniObject jUri = parseUri(uri);
    QJniObject resolver = contentResolver();
    if (jUri.isValid() == false || resolver.isValid() == false)
        return;

    /* FLAG_GRANT_READ_URI_PERMISSION | FLAG_GRANT_WRITE_URI_PERMISSION
       If the write access can't be kept, the request fails
       and the read access taken by the file dialog is preserved */
    resolver.callMethod<void>("takePersistableUriPermission", "(Landroid/net/Uri;I)V",
                              jUri.object(), jint(0x01 | 0x02));
}
