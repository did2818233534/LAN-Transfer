package dev.near

import android.app.Activity
import android.content.Context
import android.graphics.Color
import android.graphics.Rect
import android.graphics.drawable.RippleDrawable
import android.content.res.ColorStateList
import android.view.*
import android.widget.*
import org.json.JSONObject

fun Context.control(name:String, title:String, action:(View)->Unit) = ImageButton(this).apply {
    val fill = if(name=="send") "#087E70" else "#FFFFFF"
    background = RippleDrawable(ColorStateList.valueOf(0x242B8279),panel(fill,14),null)
    setImageResource(resources.getIdentifier("ic_$name","drawable",packageName))
    if(name!="send") setColorFilter(tone("#284450"))
    scaleType=ImageView.ScaleType.CENTER_INSIDE
    setPadding(dp(11),dp(11),dp(11),dp(11))
    minimumWidth=dp(46)
    minimumHeight=dp(46)
    contentDescription=title
    tooltipText=title
    setOnClickListener(action)
}

fun Activity.messageMenu(anchor:View, message:JSONObject, onAction:(String)->Unit):PopupWindow {
    val text=message.optString("name").isEmpty()
    val local=message.has("source")
    val actions=buildList {
        if(text) add("copy" to "复制")
        if(message.has("progress")) add("cancel" to "取消传输")
        else if(!text && !local) add("get" to "下载")
        if(message.isPhoto()) add("photo" to "存相册")
        else if(!text && local) add("open" to "打开")
        if(text || local) {
            if(!message.optBoolean("pending")) add("forward" to "转发")
            add("save" to "另存为")
        }
        add("multi" to "多选")
        add("delete" to "删除")
    }
    val frame=Rect()
    anchor.getWindowVisibleDisplayFrame(frame)
    val width=minOf(frame.width()-dp(24),dp(68)*actions.size+dp(12))
    val content=LinearLayout(this).apply {
        gravity=Gravity.CENTER
        setPadding(dp(5),dp(6),dp(5),dp(6))
    }
    val popup=PopupWindow(content,width,ViewGroup.LayoutParams.WRAP_CONTENT,true).apply {
        setBackgroundDrawable(panel("#FFFFFF",16).apply { setStroke(1,tone("#CAD6DE")) })
        elevation=dp(8).toFloat()
        isOutsideTouchable=true
        inputMethodMode=PopupWindow.INPUT_METHOD_NOT_NEEDED
    }
    for ((op,title) in actions) {
        val item=label(title,12,if(op=="delete")"#C43D46" else "#284450").apply {
            gravity=Gravity.CENTER
            setPadding(0,dp(9),0,dp(9))
            val icon=getDrawable(resources.getIdentifier("ic_$op","drawable",packageName))!!
            icon.mutate().setTint(tone(if(op=="delete") "#C43D46" else "#284450"))
            icon.setBounds(0,0,dp(22),dp(22))
            setCompoundDrawables(null,icon,null,null)
            compoundDrawablePadding=dp(6)
            background=RippleDrawable(ColorStateList.valueOf(0x222B8279),panel("#FFFFFF",12),null)
            setOnClickListener { popup.dismiss(); onAction(op) }
        }
        content.add(item,1f)
    }
    content.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),0)
    val xy=IntArray(2)
    anchor.getLocationOnScreen(xy)
    val x=(xy[0]+(anchor.width-width)/2).coerceIn(frame.left+dp(12),frame.right-width-dp(12))
    val top=xy[1]-content.measuredHeight-dp(10)
    val y=if(top>=frame.top+dp(8)) top else xy[1]+anchor.height+dp(10)
    popup.showAtLocation(anchor,Gravity.TOP or Gravity.LEFT,x,y)
    return popup
}
