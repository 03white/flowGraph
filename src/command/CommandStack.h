#pragma once

#include <QObject>
#include <QVector>

class Command;

// 撤销栈：上限默认 50 步，超限丢弃最旧的一条。
class CommandStack : public QObject
{
    Q_OBJECT

public:
    explicit CommandStack(int limit = 50, QObject *parent = nullptr);
    ~CommandStack() override;

    void push(Command *command);

    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }

    QString undoText() const;
    QString redoText() const;

    void undo();
    void redo();
    void clear();

    int limit() const { return m_limit; }
    void setLimit(int limit);

signals:
    void stateChanged();

private:
    QVector<Command *> m_undo;
    QVector<Command *> m_redo;
    int m_limit = 50;

    void trim();
};
