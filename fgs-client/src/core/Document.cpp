#include "Document.h"

#include <algorithm>

Document::Document()
{
    addPage(QStringLiteral("页面 1"));
}

Document::~Document()
{
    qDeleteAll(m_pages);
    m_pages.clear();
}

Page *Document::page(int index) const
{
    if (index < 0 || index >= m_pages.size())
        return nullptr;
    return m_pages.at(index);
}

Page *Document::currentPage() const
{
    return page(m_current);
}

void Document::setCurrentIndex(int index)
{
    if (m_pages.isEmpty())
        return;
    m_current = std::clamp(index, 0, int(m_pages.size()) - 1);
}

QString Document::pageName(int index) const
{
    const Page *p = page(index);
    return p ? p->name : QString();
}

QStringList Document::pageNames() const
{
    QStringList names;
    names.reserve(m_pages.size());
    for (const Page *p : m_pages)
        names << p->name;
    return names;
}

void Document::renamePage(int index, const QString &name)
{
    Page *p = page(index);
    if (!p || name.trimmed().isEmpty())
        return;
    p->name = name.trimmed();
}

bool Document::movePage(int from, int to)
{
    if (from < 0 || from >= m_pages.size() || to < 0 || to >= m_pages.size() || from == to)
        return false;

    Page *moved = m_pages.takeAt(from);
    m_pages.insert(to, moved);

    if (m_current == from)
        m_current = to;
    return true;
}

QString Document::uniquePageName() const
{
    // 找到未被占用的 "页面 N"
    int n = m_pages.size() + 1;
    QString candidate = QStringLiteral("页面 %1").arg(n);
    while (true) {
        bool used = false;
        for (const Page *p : m_pages) {
            if (p->name == candidate) {
                used = true;
                break;
            }
        }
        if (!used)
            return candidate;
        ++n;
        candidate = QStringLiteral("页面 %1").arg(n);
    }
}

Page *Document::addPage(const QString &name, int index)
{
    auto *p = new Page();
    p->name = name.trimmed().isEmpty() ? uniquePageName() : name.trimmed();
    if (index < 0 || index > m_pages.size())
        index = m_pages.size();
    m_pages.insert(index, p);
    return p;
}

void Document::insertPage(Page *p, int index)
{
    if (!p || m_pages.contains(p))
        return;
    const int clamped = std::clamp(index, 0, int(m_pages.size()));
    m_pages.insert(clamped, p);
}

Page *Document::takePage(int index)
{
    if (index < 0 || index >= m_pages.size())
        return nullptr;
    return m_pages.takeAt(index);
}

bool Document::removePage(int index)
{
    if (m_pages.size() <= 1 || index < 0 || index >= m_pages.size())
        return false;
    Page *p = m_pages.takeAt(index);
    delete p;
    m_current = std::clamp(m_current, 0, int(m_pages.size()) - 1);
    return true;
}

bool Document::contains(const Page *p) const
{
    return m_pages.contains(const_cast<Page *>(p));
}

int Document::indexOf(const Page *p) const
{
    return m_pages.indexOf(const_cast<Page *>(p));
}

void Document::clearAll()
{
    qDeleteAll(m_pages);
    m_pages.clear();
    m_current = 0;
}

void Document::reset()
{
    qDeleteAll(m_pages);
    m_pages.clear();
    m_current = 0;
    addPage(QStringLiteral("页面 1"));
}

void Document::replaceWith(Document &other)
{
    if (&other == this)
        return;
    qDeleteAll(m_pages);
    m_pages = other.m_pages;
    other.m_pages.clear();
    m_current = other.m_current;
    if (m_pages.isEmpty()) {
        m_current = 0;
        addPage(QStringLiteral("页面 1"));
    } else {
        m_current = std::clamp(m_current, 0, int(m_pages.size()) - 1);
    }
}
