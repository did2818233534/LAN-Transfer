package dev.near

import android.app.Activity
import android.app.Dialog
import android.graphics.Typeface
import android.view.Gravity
import android.view.View
import android.view.Window
import android.widget.LinearLayout
import android.widget.ScrollView

class SettingsDialog(val host:Activity,title:String):Dialog(host) {
    private val body=LinearLayout(host)
    init {
        requestWindowFeature(Window.FEATURE_NO_TITLE)
        body.orientation=LinearLayout.VERTICAL
        val inset=host.dp(22)
        body.setPadding(inset,inset,inset,inset)
        body.addView(host.label(title,20).apply {
            setTypeface(typeface,Typeface.BOLD)
            setPadding(0,0,0,host.dp(12))
        })
        setContentView(ScrollView(host).apply { addView(body) })
        window?.setBackgroundDrawable(host.panel("#FFFFFF",22))
    }

    fun put(view:View,gap:Int=0) {
        body.addView(view,LinearLayout.LayoutParams(-1,-2).apply { topMargin=host.dp(gap) })
    }

    fun option(title:String,value:String="",action:()->Unit) {
        put(LinearLayout(host).apply {
            gravity=Gravity.CENTER_VERTICAL
            minimumHeight=host.dp(54)
            background=host.panel("#F6F8FA",12)
            setPadding(host.dp(14),0,host.dp(14),0)
            add(host.label(title,16),1f)
            if(value.isNotEmpty()) add(host.label(value,14,"#086958"))
            setOnClickListener { dismiss();action() }
        },6)
    }

    override fun show() {
        super.show()
        val width=host.window.decorView.width.takeIf { it>0 } ?: host.resources.displayMetrics.widthPixels
        window?.setLayout(minOf(host.dp(400),width-host.dp(40)),-2)
    }
}

fun Activity.appearanceDialog() {
    val prefs=getSharedPreferences("appearance",0)
    val current=appearance
    SettingsDialog(this,"外观").apply {
        for ((index,name) in appearanceNames.withIndex()) {
            option(name,if(current==index) "当前" else "") {
                if(index!=current) {
                    prefs.edit().putInt("mode",index).apply()
                    this@appearanceDialog.recreate()
                }
            }
        }
        show()
    }
}
