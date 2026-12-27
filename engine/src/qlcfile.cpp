/*
  Q Light Controller Plus
  qlcfile.cpp

  Copyright (C) Heikki Junnila
                Massimo Callegari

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QCoreApplication>
#include <QFile>
#include <QUrl>

#ifdef QT_XML_LIB
#   include <QtXml>
#else
#   include <QDebug>
#endif

#if defined(WIN32) || defined(Q_OS_WIN)
#   include <windows.h>
#   include <lmcons.h>
#else
#   include <sys/types.h>
#   include <unistd.h>
#   include <pwd.h>
#endif

#if defined(Q_OS_ANDROID)
#   include <QtCore/qcoreapplication_platform.h>
#   include <QJniObject>
#   include <QSettings>
#   define SETTINGS_ANDROID_USERFOLDER "android/userfolder"
#endif

#include "qlcconfig.h"
#include "qlcfile.h"
#if defined(Q_OS_ANDROID)
#include "androidcontent.h"
#endif

bool QLCFile::m_hasWindowManager = true;

QXmlStreamReader *QLCFile::getXMLReader(const QString &path)
{
    QXmlStreamReader *reader = NULL;

    if (path.isEmpty() == true)
    {
        qWarning() << Q_FUNC_INFO
                   << "Empty path given. Not attempting to load file.";
        return reader;
    }

    QFile *file = new QFile();
    if (openFile(*file, path, QIODevice::ReadOnly | QFile::Text) == true)
    {
        reader = new QXmlStreamReader(file);
    }
    else
    {
        qWarning() << Q_FUNC_INFO << "Unable to open file:" << path;
    }

    return reader;
}

void QLCFile::releaseXMLReader(QXmlStreamReader *reader)
{
    if (reader == NULL)
        return;

    if (reader->device() != NULL)
    {
        if (reader->device()->isOpen())
            reader->device()->close();
        delete reader->device();
    }
    delete reader;
}

bool QLCFile::writeXMLHeader(QXmlStreamWriter *xml, const QString &content, const QString &author)
{
    if (xml == NULL || xml->device() == NULL)
        return false;

    xml->writeStartDocument();
    xml->writeDTD(QString("<!DOCTYPE %1>").arg(content));

    xml->writeStartElement(content);
    xml->writeAttribute("xmlns", KXMLQLCplusNamespace + content);

    xml->writeStartElement(KXMLQLCCreator);
    xml->writeTextElement(KXMLQLCCreatorName, APPNAME);
    xml->writeTextElement(KXMLQLCCreatorVersion, APPVERSION);
    if (author.isEmpty())
        xml->writeTextElement(KXMLQLCCreatorAuthor, currentUserName());
    else
        xml->writeTextElement(KXMLQLCCreatorAuthor, author);
    xml->writeEndElement(); // close KXMLQLCCreator

    return true;
}

QString QLCFile::errorString(QFile::FileError error)
{
    switch (error)
    {
    case QFile::NoError:
        return QObject::tr("No error occurred.");
    case QFile::ReadError:
        return QObject::tr("An error occurred when reading from the file.");
    case QFile::WriteError:
        return QObject::tr("An error occurred when writing to the file.");
    case QFile::FatalError:
        return QObject::tr("A fatal error occurred.");
    case QFile::ResourceError:
        return QObject::tr("Resource error occurred.");
    case QFile::OpenError:
        return QObject::tr("The file could not be opened.");
    case QFile::AbortError:
        return QObject::tr("The operation was aborted.");
    case QFile::TimeOutError:
        return QObject::tr("A timeout occurred.");
    case QFile::UnspecifiedError:
        return QObject::tr("An unspecified error occurred.");
    case QFile::RemoveError:
        return QObject::tr("The file could not be removed.");
    case QFile::RenameError:
        return QObject::tr("The file could not be renamed.");
    case QFile::PositionError:
        return QObject::tr("The position in the file could not be changed.");
    case QFile::ResizeError:
        return QObject::tr("The file could not be resized.");
    case QFile::PermissionsError:
        return QObject::tr("The file could not be accessed.");
    case QFile::CopyError:
        return QObject::tr("The file could not be copied.");
    default:
        return QObject::tr("An unknown error occurred.");
    }
}

QString QLCFile::currentUserName()
{
#if defined(WIN32) || defined(Q_OS_WIN)
    TCHAR name[UNLEN + 1];
    DWORD length = UNLEN + 1;
    if (GetUserName(name, &length))
        return QString::fromUtf16(reinterpret_cast<char16_t*>(name));
    else
        return QString("Unknown windows user");
#else
 #if defined(Q_OS_ANDROID)
    return QString(getenv("USER"));
 #else
    QString name;
    struct passwd* passwd = getpwuid(getuid());
    if (passwd == NULL)
        name.append(getenv("USER"));
    else
        name.append(passwd->pw_gecos);
    name.remove(",,,");
    return name;
 #endif
#endif
}

void QLCFile::setHasWindowManager(bool enable)
{
    m_hasWindowManager = enable;
}

bool QLCFile::hasWindowManager()
{
    return m_hasWindowManager;
}

QDir QLCFile::systemDirectory(QString path, QString extension)
{
    QDir dir;
#if defined(Q_OS_IOS)
    dir.setPath(QString("%1/%2").arg(QCoreApplication::applicationDirPath())
                                   .arg(path));
#elif defined(__APPLE__) || defined(Q_OS_MAC)
    dir.setPath(QString("%1/../%2").arg(QCoreApplication::applicationDirPath())
                                   .arg(path));
#elif defined(WIN32) || defined(Q_OS_WIN)
    dir.setPath(QString("%1%2%3").arg(QCoreApplication::applicationDirPath())
                                 .arg(QDir::separator())
                                 .arg(path));
#elif defined(Q_OS_ANDROID)
    dir.setPath(QString("assets:/%1").arg(path.remove(0, path.lastIndexOf("/") + 1)));
#else
    dir.setPath(path);
#endif

    dir.setFilter(QDir::Files);
    if (!extension.isEmpty())
        dir.setNameFilters(QStringList() << QString("*%1").arg(extension));

    return dir;
}

QDir QLCFile::userDirectory(QString path, QString fallBackPath, QStringList extensions)
{
    Q_UNUSED(fallBackPath)
    QDir dir;

#if defined(Q_OS_ANDROID)
    /* User files go in the shared storage folder picked by the user, if any,
       otherwise in the app private folder. The shared folder is a content URI:
       use QDir::filePath/path on it, since absoluteFilePath/absolutePath
       turn "content://" into "content:/" */
    QString userDataDir = QString(USERQLCPLUSDIR) + "/";
    if (path.startsWith(userDataDir) && hasUserDataFolder())
    {
        QDir root(QSettings().value(SETTINGS_ANDROID_USERFOLDER).toString());
        QString subPath = path.mid(userDataDir.length());
        if (QDir(root.filePath(subPath)).exists() == false)
            root.mkpath(subPath);
        dir.setPath(root.filePath(subPath));
    }
    else
    {
        dir.setPath(QString("%1/%2").arg(getenv("HOME")).arg(path));
    }
#elif defined(Q_WS_X11) || defined(Q_OS_LINUX)
    // If the current user is root, return the system fixture dir.
    // Otherwise return a path under user's home dir.
    if (geteuid() == 0 && QLCFile::hasWindowManager())
        dir = QDir(fallBackPath);
    else
        dir.setPath(QString("%1/%2").arg(getenv("HOME")).arg(path));
#elif defined(__APPLE__) || defined (Q_OS_MAC)
    /* User's input profile directory on OSX */
    dir.setPath(QString("%1/%2").arg(getenv("HOME")).arg(path));
#else
    /* User's input profile directory on Windows */
    LPTSTR home = (LPTSTR) malloc(256 * sizeof(TCHAR));
    GetEnvironmentVariable(TEXT("UserProfile"), home, 256);
    dir.setPath(QString("%1/%2")
                    .arg(QString::fromUtf16(reinterpret_cast<char16_t*>(home)))
                    .arg(path));
    free(home);
#endif

    // Ensure the directory exists
    if (dir.exists() == false)
        dir.mkpath(".");

    dir.setFilter(QDir::Files);
    dir.setNameFilters(extensions);

    return dir;
}

bool QLCFile::isContentUri(const QString &path)
{
    return path.startsWith("content:");
}

QString QLCFile::pathFromUrl(const QString &url)
{
    if (url.startsWith("file:"))
        return QUrl(url).toLocalFile();

    if (isContentUri(url))
        return QUrl(url).toString(QUrl::FullyEncoded);

    return url;
}

QUrl QLCFile::urlFromPath(const QString &path)
{
    if (path.isEmpty())
        return QUrl();

    // "assets:" are the files packaged in the Android application
    if (isContentUri(path) || path.startsWith("assets:") || path.contains("://"))
        return QUrl(path);

    return QUrl::fromLocalFile(path);
}

QString QLCFile::existingFileName(const QString &path)
{
#if defined(Q_OS_ANDROID)
    if (isContentUri(path))
        return AndroidContent::displayName(path);
#endif

    QFileInfo info(path);
    return info.exists() ? info.fileName() : QString();
}

bool QLCFile::openFile(QFile &file, const QString &path, QIODevice::OpenMode mode)
{
#if defined(Q_OS_ANDROID)
    if (isContentUri(path))
        return AndroidContent::open(file, path, mode);
#endif

    file.setFileName(path);
    return file.open(mode);
}

void QLCFile::persistAccess(const QString &path)
{
#if defined(Q_OS_ANDROID)
    if (isContentUri(path))
        AndroidContent::persistAccess(path);
#else
    Q_UNUSED(path)
#endif
}

bool QLCFile::setUserDataFolder(const QString &folderUri)
{
#if defined(Q_OS_ANDROID)
    /* Rebuild the tree URI in its canonical (encoded) form,
       which is the one the access was granted for */
    QJniObject uri = QJniObject::callStaticObjectMethod("android/net/Uri", "parse",
                        "(Ljava/lang/String;)Landroid/net/Uri;",
                        QJniObject::fromString(folderUri).object<jstring>());
    if (uri.isValid() == false)
        return false;

    QJniObject treeId = QJniObject::callStaticObjectMethod("android/provider/DocumentsContract",
                        "getTreeDocumentId", "(Landroid/net/Uri;)Ljava/lang/String;", uri.object());
    QJniObject authority = uri.callObjectMethod("getAuthority", "()Ljava/lang/String;");
    if (treeId.isValid() == false || authority.isValid() == false)
        return false;

    QJniObject treeUri = QJniObject::callStaticObjectMethod("android/provider/DocumentsContract",
                        "buildTreeDocumentUri", "(Ljava/lang/String;Ljava/lang/String;)Landroid/net/Uri;",
                        authority.object(), treeId.object());
    if (treeUri.isValid() == false)
        return false;

    /* The Qt folder dialog keeps only the read access across restarts.
       Keep the write access too (FLAG_GRANT_READ_URI_PERMISSION | FLAG_GRANT_WRITE_URI_PERMISSION) */
    QJniObject context(QNativeInterface::QAndroidApplication::context());
    QJniObject resolver = context.callObjectMethod("getContentResolver",
                                                   "()Landroid/content/ContentResolver;");
    resolver.callMethod<void>("takePersistableUriPermission", "(Landroid/net/Uri;I)V",
                              treeUri.object(), jint(0x01 | 0x02));

    QDir treeDir(treeUri.toString());
    if (treeDir.exists() == false)
        return false;

    /* User files go in a QLC+ folder created in the selected one
       (e.g. Documents/QLC+), unless the selected folder is already QLC+ */
    QString userFolder = treeDir.path();
    if (treeId.toString().section('/', -1).section(':', -1) != "QLC+")
    {
        if (QDir(treeDir.filePath("QLC+")).exists() == false && treeDir.mkpath("QLC+") == false)
            return false;
        userFolder = treeDir.filePath("QLC+");
    }

    /* Copy the user files stored so far in the app private folder.
       Existing files are not replaced, and the private copies are kept
       since the definitions loaded in this session still refer to them */
    QDir privateDir(QString("%1/%2").arg(getenv("HOME")).arg(USERQLCPLUSDIR));
    QDir userDir(userFolder);
    for (const QString &subDir : privateDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        QDir srcDir(privateDir.filePath(subDir));
        for (const QString &name : srcDir.entryList(QDir::Files))
        {
            QDir dstDir(userDir.filePath(subDir));
            if (dstDir.exists() == false)
                userDir.mkpath(subDir);
            if (QFile::exists(dstDir.filePath(name)))
                continue;

            QFile src(srcDir.filePath(name));
            QFile dst(dstDir.filePath(name));
            if (src.open(QIODevice::ReadOnly) && dst.open(QIODevice::WriteOnly))
                dst.write(src.readAll());
        }
    }

    QSettings().setValue(SETTINGS_ANDROID_USERFOLDER, userFolder);
    return true;
#else
    Q_UNUSED(folderUri)
    return false;
#endif
}

bool QLCFile::hasUserDataFolder()
{
#if defined(Q_OS_ANDROID)
    QString folderUri = QSettings().value(SETTINGS_ANDROID_USERFOLDER).toString();
    return folderUri.isEmpty() == false && QDir(folderUri).exists();
#else
    return true;
#endif
}

QString QLCFile::fileUrlPrefix()
{
#if defined(WIN32) || defined(Q_OS_WIN)
    return QString("file:///");
#else
    return QString("file://");
#endif
}

quint32 QLCFile::getQtRuntimeVersion()
{
    QString ver(qVersion());
    if (ver.isEmpty())
        return 0;

    QStringList digits = ver.split(".");

    return digits.at(0).toInt() * 10000 + digits.at(1).toInt() * 100 + digits.at(2).toInt();
}
