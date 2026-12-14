#pragma once
#include <QDateTime>

inline QString conversationTime(QDateTime local, qint64 previous, QDate today) {
    auto seconds = local.toSecsSinceEpoch();
    if (!local.isValid() || seconds <= 0 || (previous > 0 && seconds - previous <= 600)) return {};
    auto date = local.date();
    auto days = date.daysTo(today);
    auto clock = local.toString("HH:mm");
    if (days == 0) return clock;
    if (days == 1) return "昨天 " + clock;
    if (days >= 2 && days < 7)
        return QString("周%1 ").arg(QStringLiteral("一二三四五六日").at(date.dayOfWeek()-1)) + clock;
    auto cutoff = QDate(today.year()-1,today.month(),1).addDays(today.day()-1);
    return date.toString(date < cutoff ? "yyyy年M月d日 " : "M月d日 ") + clock;
}
