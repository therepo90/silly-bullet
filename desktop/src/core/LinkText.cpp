#include "core/LinkText.h"

#include <QUrl>

namespace {

constexpr QStringView kPunctuationAfterLink = u".,;:!?)]}'\"";

QString wordToHtml(QString word) {
    QString trailing;
    if (word.startsWith(u"https://") || word.startsWith(u"http://")) {
        while (kPunctuationAfterLink.contains(word.back())) {
            trailing.prepend(word.back());
            word.chop(1);
        }
        const QUrl url(word);
        if (url.isValid() && !url.host().isEmpty()) {
            return QString("<a href=\"%1\">%2</a>%3")
                .arg(QString::fromLatin1(url.toEncoded()).toHtmlEscaped(), word.toHtmlEscaped(),
                     trailing.toHtmlEscaped());
        }
    }
    return (word + trailing).toHtmlEscaped();
}

} // namespace

QString LinkText::toHtml(const QString& text) {
    QString html;
    QString word;
    const auto flush = [&] {
        if (!word.isEmpty())
            html += wordToHtml(word);
        word.clear();
    };
    for (const QChar c : text) {
        if (!c.isSpace()) {
            word += c;
            continue;
        }
        flush();
        html += c == u'\n' ? QString("<br>") : QString(c);
    }
    flush();
    return "<div style=\"white-space: pre-wrap\">" + html + "</div>";
}
