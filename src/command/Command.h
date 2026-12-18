#pragma once

#include <QString>

// 撤销命令基类。
// 约定：命令对象持有被操作对象的所有权（当其不在文档中时），
// 具体由各命令实现管理，避免撤销后出现悬垂指针。
class Command
{
public:
    virtual ~Command() = default;

    virtual void redo() = 0;
    virtual void undo() = 0;

    // 连续同类操作（例如按住方向键微调）可以合并成一步
    virtual bool mergeWith(Command *next)
    {
        Q_UNUSED(next)
        return false;
    }

    virtual QString text() const { return QString(); }
};
