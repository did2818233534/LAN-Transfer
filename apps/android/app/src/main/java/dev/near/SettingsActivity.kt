package dev.near

import android.app.Activity
import android.graphics.Typeface
import android.os.Bundle
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.ScrollView

class SettingsActivity:Activity() {
    override fun onCreate(state:Bundle?) {
        if (darkMode) setTheme(android.R.style.Theme_Material_NoActionBar)
        super.onCreate(state)
        val native=Native.get(this)
        val pairing=Pairing(this,native)
        val root=LinearLayout(this).apply {
            orientation=LinearLayout.VERTICAL
            setBackgroundColor(tone("#F1F5F8"))
            setOnApplyWindowInsetsListener { v,w ->
                v.setPadding(w.systemWindowInsetLeft,w.systemWindowInsetTop,w.systemWindowInsetRight,w.systemWindowInsetBottom)
                w
            }
        }
        root.addView(LinearLayout(this).apply {
            gravity=Gravity.CENTER_VERTICAL
            setBackgroundColor(tone("#FFFFFF"))
            setPadding(dp(8),dp(6),dp(8),dp(6))
            add(control("back","返回") { finish() })
            add(label("设置",18).apply {
                gravity=Gravity.CENTER
                setTypeface(typeface,Typeface.BOLD)
            },1f)
            addView(android.widget.Space(context),dp(46),1)
        })
        val body=LinearLayout(this).apply {
            orientation=LinearLayout.VERTICAL
            setPadding(dp(16),dp(12),dp(16),dp(24))
        }
        fun section(title:String) {
            body.addView(label(title,13,"#607482").apply {
                setPadding(dp(10),dp(18),0,dp(4))
            })
        }
        fun row(title:String,value:String="",action:()->Unit) {
            val item=LinearLayout(this).apply {
                gravity=Gravity.CENTER_VERTICAL
                background=panel("#FFFFFF",15)
                minimumHeight=dp(60)
                setPadding(dp(18),dp(10),dp(14),dp(10))
                add(label(title,16),1f)
                if(value.isNotEmpty()) add(label(value,14,"#607482"))
                addView(android.widget.ImageView(context).apply {
                    setImageResource(resources.getIdentifier("ic_back","drawable",packageName))
                    setColorFilter(tone("#728391"))
                    rotation=180f
                },LinearLayout.LayoutParams(dp(16),dp(16)).apply { leftMargin=dp(10) })
                setOnClickListener { action() }
            }
            body.addView(item,LinearLayout.LayoutParams(-1,-2).apply { topMargin=dp(8) })
        }
        section("设备连接")
        row(if(pairing.saved) "更换配对码" else "设置配对码") { pairing.edit() }
        if(native.last?.optBoolean("active")!=true) row("手动连接") { pairing.manual() }
        section("界面")
        row("外观",appearanceNames[appearance]) { appearanceDialog() }
        val scroll=ScrollView(this).apply {
            addView(body)
            addOnLayoutChangeListener { _,l,_,r,_,_,_,_,_ ->
                val inset=maxOf(0,(r-l-dp(640))/2)
                setPadding(inset,0,inset,0)
            }
        }
        root.addView(scroll,LinearLayout.LayoutParams(-1,0,1f))
        setContentView(root)
    }
}
