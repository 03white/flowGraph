#pragma once

#include <QString>

// 轻量 Markdown -> HTML 渲染（适配 QLabel 富文本）：
// 支持标题、粗体、斜体、行内代码、代码块、无序/有序列表、引用、分隔线、链接与换行。
namespace ai {
namespace markdown {

QString toHtml(const QString &source);

} // namespace markdown
} // namespace ai
