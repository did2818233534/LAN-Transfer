package dev.near

import java.time.Instant
import java.time.LocalDate
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.util.Locale

private val clock = DateTimeFormatter.ofPattern("HH:mm",Locale.ROOT)

fun conversationTime(seconds:Long, previous:Long, zone:ZoneId=ZoneId.systemDefault(),
                     today:LocalDate=LocalDate.now(zone)):String? {
    if (seconds<=0 || (previous>0 && seconds-previous<=600)) return null
    val local=Instant.ofEpochSecond(seconds).atZone(zone)
    val date=local.toLocalDate()
    val prefix=when(today.toEpochDay()-date.toEpochDay()) {
        0L -> ""
        1L -> "昨天 "
        in 2L..6L -> "周"+"一二三四五六日"[date.dayOfWeek.value-1]+" "
        else -> {
            val cutoff=today.withDayOfMonth(1).minusYears(1).plusDays(today.dayOfMonth-1L)
            val year=if(date<cutoff) "${date.year}年" else ""
            "$year${date.monthValue}月${date.dayOfMonth}日 "
        }
    }
    return prefix+clock.format(local)
}
