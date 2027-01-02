/*
  Q Light Controller Plus
  functioneditor.cpp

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

#include "functioneditor.h"
#include "tardis.h"
#include "doc.h"

FunctionEditor::FunctionEditor(QQuickView *view, Doc *doc, QObject *parent)
    : QObject(parent)
    , m_view(view)
    , m_doc(doc)
    , m_functionID(Function::invalidId())
    , m_previousID(-1)
    , m_function(nullptr)
    , m_functionType(Function::Undefined)
    , m_previewEnabled(false)
{
}

FunctionEditor::~FunctionEditor()
{

}

void FunctionEditor::setFunctionID(quint32 ID)
{
    bool wasRunning = false;

    if (m_function != nullptr && m_function->isRunning())
    {
        wasRunning = true;
        Tardis::instance()->enqueueAction(Tardis::FunctionStop, m_function->id(), true, false);
        m_function->stop(FunctionParent::master());
    }

    m_functionID = ID;
    m_function = m_doc->function(ID);
    if (m_function != nullptr)
        m_functionType = m_function->type();

    if (wasRunning && m_function != nullptr)
    {
        Tardis::instance()->enqueueAction(Tardis::FunctionStart, m_function->id(), false, true);
        m_function->start(m_doc->masterTimer(), FunctionParent::master());
    }
}

quint32 FunctionEditor::functionID() const
{
    return m_functionID;
}

Function::Type FunctionEditor::functionType() const
{
    return m_functionType;
}

bool FunctionEditor::previewEnabled() const
{
    return m_previewEnabled;
}

void FunctionEditor::setPreviewEnabled(bool enable)
{
    if (m_previewEnabled == enable)
        return;

    m_previewEnabled = enable;

    if (m_function == nullptr)
        return;

    if (m_previewEnabled)
    {
        if (m_function->isRunning() == false)
        {
            Tardis::instance()->enqueueAction(Tardis::FunctionStart, m_function->id(), false, true);
            m_function->start(m_doc->masterTimer(), FunctionParent::master());
        }
    }
    else
    {
        if (m_function->isRunning())
        {
            Tardis::instance()->enqueueAction(Tardis::FunctionStop, m_function->id(), true, false);
            m_function->stop(FunctionParent::master());
        }
    }
    emit previewEnabledChanged(enable);
}

QString FunctionEditor::functionName() const
{
    if (m_function == nullptr)
        return "";

    return m_function->name();
}

void FunctionEditor::setFunctionName(QString functionName)
{
    if (m_function == nullptr || m_function->name() == functionName)
        return;

    Tardis::instance()->enqueueAction(Tardis::FunctionSetName, m_function->id(), m_function->name(), functionName);

    m_function->setName(functionName);
    emit functionNameChanged(functionName);
}

int FunctionEditor::previousID() const
{
    return m_previousID;
}

void FunctionEditor::setPreviousID(int previousID)
{
    qDebug() << "Previous ID" << previousID;
    if (m_previousID == previousID)
        return;

    m_previousID = previousID;
    emit previousIDChanged(m_previousID);
}

/************************************************************************
 * Speed
 ************************************************************************/

int FunctionEditor::tempoType() const
{
    if (m_function == nullptr)
        return Function::Time;

    return m_function->tempoType();
}

void FunctionEditor::setTempoType(int tempoType)
{
    if (m_function == nullptr || m_function->tempoType() == Function::TempoType(tempoType))
        return;

    uint fadeIn = m_function->fadeInSpeed();
    uint fadeOut = m_function->fadeOutSpeed();
    uint duration = m_function->duration();

    Tardis::instance()->enqueueAction(Tardis::FunctionSetTempoType, m_function->id(), m_function->tempoType(), tempoType);

    // setTempoType converts the speeds with the local BPM.
    // Record the result, so that peers and undo don't convert them again
    m_function->setTempoType(Function::TempoType(tempoType));

    Tardis::instance()->enqueueAction(Tardis::FunctionSetFadeIn, m_function->id(), fadeIn, m_function->fadeInSpeed());
    Tardis::instance()->enqueueAction(Tardis::FunctionSetDuration, m_function->id(), duration, m_function->duration());
    Tardis::instance()->enqueueAction(Tardis::FunctionSetFadeOut, m_function->id(), fadeOut, m_function->fadeOutSpeed());

    emit tempoTypeChanged(tempoType);
}

int FunctionEditor::fadeInSpeed() const
{
    if (m_function == nullptr)
        return Function::defaultSpeed();

    return m_function->fadeInSpeed();
}

void FunctionEditor::setFadeInSpeed(int fadeInSpeed)
{
    if (m_function == nullptr)
        return;

    if (m_function->fadeInSpeed() == (uint)fadeInSpeed)
        return;

    int hold = holdSpeed();

    Tardis::instance()->enqueueAction(Tardis::FunctionSetFadeIn, m_function->id(), m_function->fadeInSpeed(), fadeInSpeed);
    m_function->setFadeInSpeed(fadeInSpeed);
    emit fadeInSpeedChanged(fadeInSpeed);

    // the duration includes the fade in, so update it to preserve the hold time.
    // Other Function types don't expose a hold time
    if (m_function->type() == Function::RGBMatrixType || m_function->type() == Function::EFXType)
        setHoldSpeed(hold);
}

int FunctionEditor::holdSpeed() const
{
    if (m_function == nullptr)
        return Function::defaultSpeed();

    return Function::speedSubtract(m_function->duration(), m_function->fadeInSpeed());
}

void FunctionEditor::setHoldSpeed(int holdSpeed)
{
    if (m_function == nullptr)
        return;

    uint duration = Function::speedAdd(m_function->fadeInSpeed(), holdSpeed);
    if (m_function->duration() == duration)
        return;

    Tardis::instance()->enqueueAction(Tardis::FunctionSetDuration, m_function->id(), m_function->duration(), duration);
    m_function->setDuration(duration);

    emit holdSpeedChanged(holdSpeed);
    emit durationChanged(duration);
}

int FunctionEditor::fadeOutSpeed() const
{
    if (m_function == nullptr)
        return Function::defaultSpeed();

    return m_function->fadeOutSpeed();
}

void FunctionEditor::setFadeOutSpeed(int fadeOutSpeed)
{
    if (m_function == nullptr)
        return;

    if (m_function->fadeOutSpeed() == (uint)fadeOutSpeed)
        return;

    Tardis::instance()->enqueueAction(Tardis::FunctionSetFadeOut, m_function->id(), m_function->fadeOutSpeed(), fadeOutSpeed);
    m_function->setFadeOutSpeed(fadeOutSpeed);
    emit fadeOutSpeedChanged(fadeOutSpeed);
}

int FunctionEditor::duration() const
{
    if (m_function == nullptr)
        return Function::defaultSpeed();

    return m_function->duration();
}

/************************************************************************
 * Run order and direction
 ************************************************************************/

int FunctionEditor::runOrder() const
{
    if (m_function == nullptr)
        return Function::Loop;

    return m_function->runOrder();
}

void FunctionEditor::setRunOrder(int runOrder)
{
    if (m_function == nullptr || m_function->runOrder() == Function::RunOrder(runOrder))
        return;

    Tardis::instance()->enqueueAction(Tardis::FunctionSetRunOrder, m_function->id(), m_function->runOrder(), runOrder);

    m_function->setRunOrder(Function::RunOrder(runOrder));
    emit runOrderChanged(runOrder);
}

int FunctionEditor::direction() const
{
    if (m_function == nullptr)
        return Function::Forward;

    return m_function->direction();
}

void FunctionEditor::setDirection(int direction)
{
    if (m_function == nullptr || m_function->direction() == Function::Direction(direction))
        return;

    Tardis::instance()->enqueueAction(Tardis::FunctionSetDirection, m_function->id(), m_function->direction(), direction);

    m_function->setDirection(Function::Direction(direction));
    emit directionChanged(direction);
}

void FunctionEditor::deleteItems(QVariantList list)
{
    Q_UNUSED(list)
}

bool FunctionEditor::requestDeleteItems()
{
    if (m_editorObjectName.isEmpty() || m_view == nullptr)
        return false;

    QQuickItem *editorItem = qobject_cast<QQuickItem *>
            (m_view->rootObject()->findChild<QObject *>(m_editorObjectName));

    if (editorItem == nullptr)
        return false;

    return QMetaObject::invokeMethod(editorItem, "deleteSelectedItems");
}

