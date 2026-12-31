#include "CommandStack.h"

#include "Command.h"

#include <algorithm>

CommandStack::CommandStack(int limit, QObject *parent)
    : QObject(parent)
    , m_limit(std::max(1, limit))
{
}

CommandStack::~CommandStack()
{
    // 析构期间不发信号：此时接收方（窗口控件）可能已经销毁
    qDeleteAll(m_undo);
    m_undo.clear();
    qDeleteAll(m_redo);
    m_redo.clear();
}

void CommandStack::push(Command *command)
{
    if (!command)
        return;

    command->redo();

    if (!m_undo.isEmpty() && m_undo.last()->mergeWith(command)) {
        delete command;
    } else {
        m_undo.append(command);
        trim();
    }

    qDeleteAll(m_redo);
    m_redo.clear();
    emit stateChanged();
}

QString CommandStack::undoText() const
{
    return m_undo.isEmpty() ? QString() : m_undo.last()->text();
}

QString CommandStack::redoText() const
{
    return m_redo.isEmpty() ? QString() : m_redo.last()->text();
}

void CommandStack::undo()
{
    if (m_undo.isEmpty())
        return;
    Command *command = m_undo.takeLast();
    command->undo();
    m_redo.append(command);
    emit stateChanged();
}

void CommandStack::redo()
{
    if (m_redo.isEmpty())
        return;
    Command *command = m_redo.takeLast();
    command->redo();
    m_undo.append(command);
    emit stateChanged();
}

void CommandStack::clear()
{
    qDeleteAll(m_undo);
    m_undo.clear();
    qDeleteAll(m_redo);
    m_redo.clear();
    emit stateChanged();
}

void CommandStack::setLimit(int limit)
{
    m_limit = std::max(1, limit);
    trim();
}

void CommandStack::trim()
{
    while (m_undo.size() > m_limit) {
        delete m_undo.takeFirst();
    }
}
