#include "ui/component/popup/ContextMenu.h"

namespace {

const char *kMenuStyle = R"(
QMenu#ContextMenu {
    background: #FFFFFF;
    border: 1px solid #E5E6EB;
    border-radius: 10px;
    padding: 5px;
}
QMenu#ContextMenu::item {
    background: transparent;
    color: #1F2329;
    font-size: 13px;
    padding: 6px 28px 6px 12px;
    border-radius: 6px;
}
QMenu#ContextMenu::item:selected {
    background: #EEF3FF;
    color: #3668D8;
}
QMenu#ContextMenu::item:disabled {
    color: #C9CDD4;
}
QMenu#ContextMenu::separator {
    height: 1px;
    background: #EEF0F3;
    margin: 4px 8px;
}
QMenu#ContextMenu::right-arrow {
    width: 8px;
    height: 8px;
    margin-right: 8px;
}
)";

} // namespace

ContextMenu::ContextMenu(QWidget *parent)
    : QMenu(parent)
{
    setObjectName(QStringLiteral("ContextMenu"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setStyleSheet(QString::fromUtf8(kMenuStyle));
}
