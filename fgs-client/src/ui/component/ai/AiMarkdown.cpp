#include "ui/component/ai/AiMarkdown.h"

#include <QRegularExpression>
#include <QStringList>
#include <QVector>

namespace {

const char *kCodeStyle =
    "font-family:Menlo,Consolas,'Courier New',monospace;background-color:#F2F3F5;"
    "color:#C7254E;padding:1px 4px;border-radius:3px;font-size:12px;";

QString renderInline(const QString &raw)
{
    QString text = raw.toHtmlEscaped();
    QStringList tokens;
    QString withTokens;

    // Code spans first, so markdown markers inside them are not interpreted.
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i) == QLatin1Char('`')) {
            const int end = text.indexOf(QLatin1Char('`'), i + 1);
            if (end > i) {
                const QString code = text.mid(i + 1, end - i - 1);
                const QString token = QStringLiteral("\x01%1\x02").arg(tokens.size());
                tokens.append(QStringLiteral("<span style=\"%1\">%2</span>")
                                  .arg(QString::fromLatin1(kCodeStyle), code));
                withTokens += token;
                i = end;
                continue;
            }
        }
        withTokens += text.at(i);
    }

    // Links: [text](url)
    static const QRegularExpression linkRe(QStringLiteral("\\[([^\\]]+)\\]\\(([^)]+)\\)"));
    withTokens.replace(linkRe,
                       QStringLiteral("<a style=\"color:#3668D8;text-decoration:none;\" href=\"\\2\">\\1</a>"));

    // Bold: **text**
    static const QRegularExpression boldRe(QStringLiteral("\\*\\*([^*]+)\\*\\*"));
    withTokens.replace(boldRe, QStringLiteral("<b style=\"color:#1F2329;\">\\1</b>"));

    // Italic: *text*
    static const QRegularExpression italicRe(QStringLiteral("(^|[^*])\\*([^*\\n]+)\\*"));
    withTokens.replace(italicRe, QStringLiteral("\\1<i>\\2</i>"));

    for (int i = 0; i < tokens.size(); ++i) {
        withTokens.replace(QStringLiteral("\x01%1\x02").arg(i), tokens.at(i));
    }
    return withTokens;
}

bool isFence(const QString &trimmed)
{
    return trimmed.startsWith(QStringLiteral("```"));
}

int headingLevel(const QString &trimmed)
{
    int level = 0;
    while (level < trimmed.size() && trimmed.at(level) == QLatin1Char('#'))
        ++level;
    if (level >= 1 && level <= 4 && level < trimmed.size()
        && trimmed.at(level) == QLatin1Char(' ')) {
        return level;
    }
    return 0;
}

} // namespace

namespace ai {
namespace markdown {

QString toHtml(const QString &source)
{
    QString text = source;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList lines = text.split(QLatin1Char('\n'));

    QString html = QStringLiteral("<div style=\"font-size:13px;color:#1F2329;line-height:1.55;\">");
    int i = 0;
    while (i < lines.size()) {
        const QString line = lines.at(i);
        const QString trimmed = line.trimmed();

        // Fenced code block
        if (isFence(trimmed)) {
            QString code;
            ++i;
            while (i < lines.size() && !isFence(lines.at(i).trimmed())) {
                if (!code.isEmpty())
                    code += QLatin1Char('\n');
                code += lines.at(i);
                ++i;
            }
            if (i < lines.size())
                ++i; // skip closing fence
            html += QStringLiteral(
                        "<table cellspacing=\"0\" cellpadding=\"8\" width=\"100%\" "
                        "style=\"margin:4px 0;\"><tr><td bgcolor=\"#F7F8FA\">"
                        "<pre style=\"margin:0;font-family:Menlo,Consolas,'Courier New',monospace;"
                        "font-size:12px;color:#1F2329;white-space:pre-wrap;\">%1</pre>"
                        "</td></tr></table>")
                        .arg(code.toHtmlEscaped());
            continue;
        }

        // Blank line -> paragraph break
        if (trimmed.isEmpty()) {
            ++i;
            continue;
        }

        // Heading
        if (const int level = headingLevel(trimmed); level > 0) {
            const int size = level == 1 ? 17 : (level == 2 ? 15 : 14);
            html += QStringLiteral(
                        "<div style=\"font-size:%1px;font-weight:600;color:#1F2329;"
                        "margin:4px 0 4px 0;\">%2</div>")
                        .arg(size)
                        .arg(renderInline(trimmed.mid(level + 1).trimmed()));
            ++i;
            continue;
        }

        // Horizontal rule
        if (trimmed == QLatin1String("---") || trimmed == QLatin1String("***")) {
            html += QStringLiteral(
                "<div style=\"border-top:1px solid #E5E6EB;margin:8px 0;height:1px;\"></div>");
            ++i;
            continue;
        }

        // Unordered list
        if (trimmed.startsWith(QStringLiteral("- ")) || trimmed.startsWith(QStringLiteral("* "))) {
            html += QStringLiteral("<ul style=\"margin:2px 0 6px 0;padding-left:18px;\">");
            while (i < lines.size()) {
                const QString item = lines.at(i).trimmed();
                if (!(item.startsWith(QStringLiteral("- "))
                      || item.startsWith(QStringLiteral("* "))))
                    break;
                html += QStringLiteral("<li style=\"margin:2px 0;\">%1</li>")
                            .arg(renderInline(item.mid(2)));
                ++i;
            }
            html += QStringLiteral("</ul>");
            continue;
        }

        // Ordered list
        static const QRegularExpression orderedRe(QStringLiteral("^\\d+\\.\\s+(.*)$"));
        if (orderedRe.match(trimmed).hasMatch()) {
            html += QStringLiteral("<ol style=\"margin:2px 0 6px 0;padding-left:20px;\">");
            while (i < lines.size()) {
                const auto match = orderedRe.match(lines.at(i).trimmed());
                if (!match.hasMatch())
                    break;
                html += QStringLiteral("<li style=\"margin:2px 0;\">%1</li>")
                            .arg(renderInline(match.captured(1)));
                ++i;
            }
            html += QStringLiteral("</ol>");
            continue;
        }

        // Blockquote
        if (trimmed.startsWith(QLatin1Char('>'))) {
            QString quote;
            while (i < lines.size()) {
                const QString item = lines.at(i).trimmed();
                if (!item.startsWith(QLatin1Char('>')))
                    break;
                QString content = item.mid(1).trimmed();
                if (!quote.isEmpty())
                    quote += QStringLiteral("<br>");
                quote += renderInline(content);
                ++i;
            }
            html += QStringLiteral(
                        "<div style=\"border-left:3px solid #C7D8FF;padding:2px 0 2px 10px;"
                        "margin:4px 0;color:#4E5969;\">%1</div>")
                        .arg(quote);
            continue;
        }

        // Paragraph: collect consecutive normal lines
        QString paragraph;
        while (i < lines.size()) {
            const QString current = lines.at(i);
            const QString currentTrim = current.trimmed();
            if (currentTrim.isEmpty() || isFence(currentTrim)
                || headingLevel(currentTrim) > 0
                || currentTrim.startsWith(QStringLiteral("- "))
                || currentTrim.startsWith(QStringLiteral("* "))
                || currentTrim.startsWith(QLatin1Char('>'))
                || orderedRe.match(currentTrim).hasMatch()
                || currentTrim == QLatin1String("---") || currentTrim == QLatin1String("***")) {
                break;
            }
            if (!paragraph.isEmpty())
                paragraph += QStringLiteral("<br>");
            paragraph += renderInline(currentTrim);
            ++i;
        }
        if (paragraph.isEmpty() && i < lines.size()) {
            paragraph = renderInline(lines.at(i).trimmed());
            ++i;
        }
        html += QStringLiteral("<div style=\"margin:0 0 6px 0;\">%1</div>").arg(paragraph);
    }
    html += QStringLiteral("</div>");
    return html;
}

} // namespace markdown
} // namespace ai
