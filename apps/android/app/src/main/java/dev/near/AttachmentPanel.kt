package dev.near

import android.app.Activity
import android.graphics.Color
import android.view.Gravity
import android.view.View
import android.view.inputmethod.InputMethodManager
import android.widget.LinearLayout

class AttachmentPanel(private val host:Activity):LinearLayout(host) {
    init {
        visibility=GONE
        setBackgroundColor(host.tone("#F1F5F8"))
        setPadding(host.dp(8),host.dp(20),host.dp(8),host.dp(24))
        gravity=Gravity.START
        for ((icon,title) in listOf("photo" to "图片","folder" to "文件")) {
            val item=LinearLayout(host).apply {
                orientation=VERTICAL
                gravity=Gravity.CENTER
                contentDescription=title
                val button=android.widget.ImageView(host).apply {
                    setImageResource(resources.getIdentifier("ic_$icon","drawable",host.packageName))
                    setColorFilter(host.tone("#284450"))
                    background=host.panel("#FFFFFF",16)
                    scaleType=android.widget.ImageView.ScaleType.FIT_CENTER
                    val inset=host.dp(16)
                    setPadding(inset,inset,inset,inset)
                }
                addView(button,LayoutParams(host.dp(60),host.dp(60)))
                addView(host.label(title,13,"#526674").apply {
                    gravity=Gravity.CENTER
                    setPadding(0,host.dp(7),0,0)
                })
                setOnClickListener {
                    close()
                    host.pickAttachment(icon=="photo")
                }
            }
            addView(item,LayoutParams(minOf(host.dp(100),resources.displayMetrics.widthPixels/4),LayoutParams.WRAP_CONTENT))
        }
    }

    fun close() { visibility=GONE }

    fun toggle() {
        if (visibility==VISIBLE) return close()
        host.getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(windowToken,0)
        visibility=VISIBLE
    }
}
