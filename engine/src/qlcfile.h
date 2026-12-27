/*
  Q Light Controller Plus
  qlcfile.h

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

#ifndef QLCFILE_H
#define QLCFILE_H

#include <QFile>
#include <QUrl>
#include <QDir>

class QXmlStreamReader;
class QXmlStreamWriter;
#ifdef QT_XML_LIB
class QDomDocument;
class QDomElement;
#endif
class QString;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCplusNamespace QStringLiteral("http://www.qlcplus.org/")

// File extensions
#define KExtFixture          QStringLiteral(".qxf")  // 'Q'LC+ 'X'ml 'F'ixture
#define KExtFixtureList      QStringLiteral(".qxfl") // 'Q'LC+ 'X'ml 'F'ixture 'L'ist
#define KExtWorkspace        QStringLiteral(".qxw")  // 'Q'LC+ 'X'ml 'W'orkspace
#define KExtInputProfile     QStringLiteral(".qxi")  // 'Q'LC+ 'X'ml 'I'nput profile
#define KExtModifierTemplate QStringLiteral(".qxmt") // 'Q'LC+ 'X'ml 'M'odifier 'T'emplate
#define KExtColorFilters     QStringLiteral(".qxcf") // 'Q'LC+ 'X'ml 'C'olor 'F'ilters

#if defined(WIN32) || defined(Q_OS_WIN)
#   define KExtPlugin    QStringLiteral(".dll")   // Dynamic-Link Library
#elif defined(__APPLE__) || defined(Q_OS_MAC)
#   define KExtPlugin    QStringLiteral(".dylib") // DYnamic LIBrary
#else
#   define KExtPlugin    QStringLiteral(".so")    // Shared Object
#endif

// Generic XML tags common for all documents
#define KXMLQLCCreator          QStringLiteral("Creator")
#define KXMLQLCCreatorName      QStringLiteral("Name")
#define KXMLQLCCreatorVersion   QStringLiteral("Version")
#define KXMLQLCCreatorAuthor    QStringLiteral("Author")

// share fixture list tag
#define KXMLQLCFixturesList QStringLiteral("FixtureList")

// True and false
#define KXMLQLCTrue  QStringLiteral("True")
#define KXMLQLCFalse QStringLiteral("False")

class QLCFile final
{
public:
    /**
     * Request a QXmlStreamReader for an XML file
     *
     * @param path Path to the file to read
     * @return QXmlStreamReader (unitialized if not successful)
     */
    static QXmlStreamReader *getXMLReader(const QString& path);

    /**
     * Release an existing instance of an XML reader, by closing
     * the device file, and freeing the resources
     */
    static void releaseXMLReader(QXmlStreamReader *reader);

    /**
     * Write a common XML header on the given document
     *
     * @param xml The instance of a XML writer
     * @param content The content type (Settings, Workspace)
     * @param author The file's author (overridden by current user name if empty)
     * @return true on success, false on failure
     */
    static bool writeXMLHeader(QXmlStreamWriter *xml, const QString& content, const QString& author = QString());

    /**
     * Get a string that gives a textual description for the given file
     * error code.
     *
     * @param error The error code to get description for
     * @return Short description of the given file error
     */
    static QString errorString(QFile::FileError error);

    /**
     * Get the current user name (to be written in a file's "Author" tags).
     * On unix, the user name is whatever's been written to the user's passwd
     * entry.
     *
     * @return Current user name.
     */
    static QString currentUserName();

    /**
     * Method called just once to set the m_hasWindowManager flag
     */
    static void setHasWindowManager(bool enable);

    /**
     * Return if the current platform provides a window manager
     */
    static bool hasWindowManager();

    /**
     * @brief systemDirectory returns a system dependant QDir based
     *        on a QLC+ hardcoded path and a QLC+ hardcoded extension
     * @param path
     * @param extension
     * @return
     */
    static QDir systemDirectory(QString path, QString extension = QString());

    /**
     * @brief systemDirectory returns a system dependant QDir based
     *        on a QLC+ hardcoded path and a list of QLC+ hardcoded extensions
     * @param path
     * @param extension
     * @return
     */
    static QDir userDirectory(QString path, QString fallBackPath, QStringList extensions);

    /**
     * Android only: set the shared storage folder picked by the user
     * (a content tree URI, e.g. Documents) where a QLC+ folder is created
     * to store user files. Read and write access to the folder is kept
     * across restarts, and the user files stored so far in the app
     * private folder are copied there.
     *
     * @return true on success, false on failure or on other platforms
     */
    static bool setUserDataFolder(const QString& folderUri);

    /*
     * Paths of the files selected by the user.
     *
     * On Android they are "content:" URIs, which can't be altered in any way,
     * since the access is granted for that exact string. Use the following
     * methods to handle them like any other path, and don't use QFile,
     * QFileInfo or QDir directly. See AndroidContent for the details.
     */

    /** Return true if the given path is an Android "content:" URI */
    static bool isContentUri(const QString& path);

    /**
     * Convert a URL selected in a file dialog to a path to be stored and
     * used with the other methods. "file:" URLs are converted to local paths.
     * "content:" URIs are fully encoded again, since QML decodes some
     * characters (e.g. spaces). Any other string is returned unchanged.
     */
    static QString pathFromUrl(const QString& url);

    /**
     * Convert a path to a URL that can be loaded by QML and Qt Multimedia.
     * Strings that already are URLs, like Android "content:" and "assets:"
     * ones, are preserved.
     */
    static QUrl urlFromPath(const QString& path);

    /**
     * Return the name of the file at the given path, or an empty string
     * if it doesn't exist or it is not accessible.
     */
    static QString existingFileName(const QString& path);

    /** Open the file at the given path. Return true on success */
    static bool openFile(QFile& file, const QString& path, QIODevice::OpenMode mode);

    /**
     * Keep the read and write access to a file just selected by the user
     * across restarts. It does nothing if the path is not a "content:" URI.
     */
    static void persistAccess(const QString& path);

    /**
     * Return true if user files can be stored. On Android this requires
     * a shared storage folder set with setUserDataFolder
     */
    static bool hasUserDataFolder();

    /** @brief Return a OS dependent prefix used for local file URLs.
      *        Linux and macOS needs "file://", while Windows needs "file:///" */
    static QString fileUrlPrefix();

    /**
     * @brief getQtVersion get the runtime Qt version as number. E.g. 50602
     */
    static quint32 getQtRuntimeVersion();

private:
    static bool m_hasWindowManager;
};

/** @} */

#endif
