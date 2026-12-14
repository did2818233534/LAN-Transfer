package dev.near

import android.content.Context
import android.content.res.Configuration
import android.graphics.Color

val appearanceNames=listOf("跟随系统","浅色","深色")
val Context.appearance get() = getSharedPreferences("appearance",0).getInt("mode",0).coerceIn(0,2)
val Context.darkMode get() = when(appearance) {
    1 -> false
    2 -> true
    else -> resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
}

private val nightColors = mapOf(
    "#F1F5F8" to "#14181D", "#FFFFFF" to "#232A31", "#F6F8FA" to "#191F25",
    "#203943" to "#E6EDF3", "#284450" to "#DAE5ED", "#526674" to "#BCCAD4",
    "#607482" to "#AFBECA", "#728391" to "#97AAB9", "#DBE3EA" to "#323D47",
    "#CED9E1" to "#41505C", "#CAD6DE" to "#41505C", "#086958" to "#78E4C7",
    "#E4F5EF" to "#173E37", "#D7F5EB" to "#174C41", "#A7DECB" to "#317968",
    "#16896F" to "#50D6B7", "#C43D46" to "#FF929B"
)
fun Context.tone(color:String) = Color.parseColor(if(darkMode) nightColors[color] ?: color else color)
