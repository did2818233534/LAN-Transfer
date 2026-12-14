package dev.near

import android.app.Activity
import android.widget.EditText
import android.widget.LinearLayout
import android.view.WindowManager
import org.json.JSONObject

fun Activity.editDeviceName(current:String, saved:(String)->Unit) {
    val dialog=SettingsDialog(this,"设备名称")
    val field=EditText(this).apply {
        isSingleLine=true
        setTextColor(tone("#203943"))
        setHintTextColor(tone("#728391"))
        background=panel("#F6F8FA",12).apply { setStroke(dp(1),tone("#CED9E1")) }
        setPadding(dp(14),dp(12),dp(14),dp(12))
        hint="输入设备名称"
        setText(current)
        selectAll()
    }
    dialog.put(field,6)
    dialog.put(label("最多 32 个字符，留空恢复默认名称",13,"#607482"),8)
    val save=pill("保存") {
        val value=field.text.toString().trim()
        if(value.codePointCount(0,value.length)>32 || value.any { it.isISOControl() }) {
            field.error="请输入不超过 32 个字符的单行名称"
        } else {
            Native.get(this).submit(JSONObject().put("op","deviceName").put("value",value))
            saved(value)
            dialog.dismiss()
        }
    }
    dialog.put(LinearLayout(this).apply {
        add(pill("取消"){dialog.dismiss()}.apply {
            background=panel("#F6F8FA",12)
            setTextColor(tone("#284450"))
        },1f)
        add(save,1f,10)
    },20)
    dialog.show()
    field.requestFocus()
    dialog.window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE)
}
