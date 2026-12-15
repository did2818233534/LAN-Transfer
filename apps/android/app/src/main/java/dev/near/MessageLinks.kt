package dev.near

import android.graphics.Color
import android.text.SpannableString
import android.text.style.ForegroundColorSpan
import android.text.style.UnderlineSpan
import android.widget.TextView

private val webLink = Regex("""(?i)(?<![a-z0-9_])(?:https?://|www\.)[^\s\p{Z}\p{Cc}<>"，。！？；：、【】（）《》“”‘’]+""")

// Styling only. Keep all click/long-press events on the message row.
fun TextView.highlightLinks() {
    val styled=SpannableString(text)
    val color=Color.parseColor(if(context.darkMode) "#76BFFF" else "#075EB8")
    for (match in webLink.findAll(text)) {
        var url=match.value.trimEnd('.',',','!','?',':',';','\'')
        if(url.endsWith(")") && url.count { it==')' }>url.count { it=='(' }) url=url.dropLast(1)
        if(url.endsWith("]") && !url.contains('[')) url=url.dropLast(1)
        val target=if(url.startsWith("www.",true)) "https://$url" else url
        if(android.net.Uri.parse(target).host.isNullOrBlank()) continue
        val start=match.range.first
        val end=start+url.length
        styled.setSpan(ForegroundColorSpan(color),start,end,android.text.Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        styled.setSpan(UnderlineSpan(),start,end,android.text.Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
    }
    text=styled
}
