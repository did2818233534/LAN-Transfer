package dev.near

import android.app.Activity
import android.graphics.Typeface
import android.os.Bundle
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.ScrollView

class SettingsActivity:Activity() {
    private lateinit var portrait:LinearLayout
    private fun showAvatar(value:String) {
        portrait.removeAllViews()
        portrait.addView(avatarView(value),dp(44),dp(44))
    }
    private fun updateAvatar(value:String) {
        Native.get(this).submit(org.json.JSONObject().put("op","avatar").put("value",value))
        showAvatar(value)
    }
    override fun onActivityResult(code:Int,result:Int,data:android.content.Intent?) {
        super.onActivityResult(code,result,data)
        if(code==4 && result==RESULT_OK) {
            val uri=data?.data ?: data?.clipData?.getItemAt(0)?.uri ?: return
            importAvatar(uri,::updateAvatar)
        }
    }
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
        fun row(title:String,value:String="",photo:Boolean=false,detail:android.widget.TextView?=null,action:()->Unit) {
            val item=LinearLayout(this).apply {
                gravity=Gravity.CENTER_VERTICAL
                background=panel("#FFFFFF",15)
                minimumHeight=dp(60)
                setPadding(dp(18),dp(10),dp(14),dp(10))
                add(label(title,16),if(detail==null) 1f else 0f)
                if(detail!=null) add(detail,1f,12)
                if(photo) {
                    portrait=LinearLayout(context)
                    addView(portrait)
                    showAvatar(native.last?.optString("avatar") ?: "0")
                }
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
        row("我的头像",photo=true) { chooseAvatar(::updateAvatar) }
        var name=native.last?.optString("deviceName").orEmpty()
        val fallback="设备 "+native.last?.optString("me").orEmpty().take(6)
        val detail=label(name.ifEmpty { fallback },14,"#607482").apply {
            gravity=Gravity.END
            maxLines=1
            ellipsize=android.text.TextUtils.TruncateAt.END
        }
        row("设备名称",detail=detail) {
            editDeviceName(name) {
                name=it
                detail.text=name.ifEmpty { fallback }
            }
        }
        section("设备连接")
        row(if(pairing.saved) "更换配对码" else "设置配对码") { pairing.edit() }
        if(native.last?.optBoolean("active")!=true) row("手动连接") { pairing.manual() }
        section("界面")
        if(android.os.Build.VERSION.SDK_INT>=30) row("无线 ADB 截图") { adbSettings() }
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
