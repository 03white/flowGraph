// fgs-core 独立冒烟测试：不依赖 Qt Widgets / UI，可直接由 CTest 运行。
#include "core/Document.h"
#include "core/Flowchart.h"

#include <QSizeF>
#include <QString>
#include <QStringList>

#include <iostream>

namespace {

int g_failures = 0;

void expect(bool condition, const char *what)
{
    if (condition) {
        std::cout << "PASS " << what << '\n';
    } else {
        std::cerr << "FAIL " << what << '\n';
        ++g_failures;
    }
}

} // namespace

int main()
{
    // 文档/页面模型基础能力
    Document doc;
    expect(doc.pageCount() == 1, "document starts with one page");
    const QString renamed = QStringLiteral("流程页");
    doc.renamePage(0, renamed);
    expect(doc.pageName(0) == renamed, "rename page works");
    Page *added = doc.addPage();
    expect(added != nullptr && doc.pageCount() == 2, "add page works");
    expect(doc.removePage(1), "remove page works");
    expect(doc.pageCount() == 1, "document keeps at least one page");

    // 流程图 JSON 解析与自动排版
    const QString reply = QStringLiteral(R"(
```json
{
  "title": "示例流程",
  "direction": "TB",
  "nodes": [
    {"id": "n1", "type": "start", "label": "开始"},
    {"id": "n2", "type": "process", "label": "处理"},
    {"id": "n3", "type": "end", "label": "结束"}
  ],
  "edges": [
    {"from": "n1", "to": "n2"},
    {"from": "n2", "to": "n3", "label": "完成"}
  ]
}
```
)");
    flowchart::Spec spec;
    QString error;
    expect(flowchart::parseSpec(reply, &spec, &error), "parse flowchart spec from markdown");
    expect(spec.nodes.size() == 3 && spec.edges.size() == 2, "parsed node/edge counts");
    const flowchart::Layout layout = flowchart::layoutSpec(spec, QSizeF(900, 700));
    expect(layout.nodes.size() == 3, "layout produces nodes");
    expect(layout.edges.size() == 2, "layout produces edges");
    expect(layout.requiredSize.width() > 0 && layout.requiredSize.height() > 0,
           "layout computes required size");

    if (g_failures > 0) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "All core smoke checks passed\n";
    return 0;
}
