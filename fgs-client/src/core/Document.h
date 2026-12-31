#pragma once

#include "Page.h"

#include <QString>
#include <QStringList>
#include <QVector>

// 多页面文档：持有全部 Page 对象（所有权），记录当前页。
// 页对象地址稳定，撤销命令保存的 Page* 在页面切换后依然有效。
class Document
{
public:
    Document();
    ~Document();

    Document(const Document &) = delete;
    Document &operator=(const Document &) = delete;

    int pageCount() const { return m_pages.size(); }
    Page *page(int index) const;
    Page *currentPage() const;
    int currentIndex() const { return m_current; }
    void setCurrentIndex(int index);

    QString pageName(int index) const;
    QStringList pageNames() const;
    void renamePage(int index, const QString &name);
    bool movePage(int from, int to);

    QString uniquePageName() const;

    // 新建空白页并插入（index < 0 表示追加），返回新页指针
    Page *addPage(const QString &name = QString(), int index = -1);
    // 接管已存在页面的所有权（撤销恢复用）
    void insertPage(Page *page, int index);
    // 摘除页面但不删除，返回其指针
    Page *takePage(int index);
    // 删除页面，至少保留 1 页
    bool removePage(int index);

    bool contains(const Page *page) const;
    int indexOf(const Page *page) const;

    void clearAll(); // 清空全部页面（仅加载/重建时使用）
    void reset(); // 重置为单个空白页
    void replaceWith(Document &other);

private:
    QVector<Page *> m_pages;
    int m_current = 0;
};
