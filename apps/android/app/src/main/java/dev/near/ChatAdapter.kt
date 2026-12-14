package dev.near

import android.content.Context
import android.graphics.*
import android.graphics.drawable.GradientDrawable
import android.util.Base64
import android.view.*
import android.widget.*
import java.text.SimpleDateFormat
import java.util.*
import org.json.JSONObject as Msg

fun Context.dp(n:Int) = (resources.displayMetrics.density*n).toInt()
fun Context.panel(color:String,radius:Int=14) = GradientDrawable().also {
    it.cornerRadius = dp(radius).toFloat()
    it.setColor(Color.parseColor(color))
}
fun Context.label(s:String,sp:Int=15,c:String="#163739") = TextView(this).apply {
    text = s
    textSize = sp.toFloat()
    setTextColor(Color.parseColor(c))
}
fun Context.pill(s:String,click:()->Unit) = label(s,14,"#FFFFFF").apply {
    gravity=Gravity.CENTER
    background=panel("#11665F",12)
    setPadding(dp(13),dp(11),dp(13),dp(11))
    setOnClickListener { click() }
}
fun LinearLayout.add(v:View,weight:Float=0f,gap:Int=0) {
    addView(v,LinearLayout.LayoutParams(if(weight>0)0 else -2,-2,weight).apply { leftMargin=context.dp(gap) })
}
fun typeOf(name:String) = when(val ext=name.substringAfterLast('.',"FILE").uppercase()) {
    "DOC","DOCX" -> "Word"
    "XLS","XLSX" -> "Excel"
    "PPT","PPTX" -> "PPT"
    else -> ext.take(8)
}
class ChatAdapter(val ctx: Context): BaseAdapter() {
    val rows=mutableListOf<Msg>()
    val selected=mutableSetOf<String>()
    override fun getCount() = rows.size
    override fun getItem(i:Int) = rows[i]
    override fun getItemId(i:Int) = i.toLong()
    override fun getView(i:Int,old:View?,parent:ViewGroup): View = with(ctx) {
        val m=rows[i]
        val mine=m.optBoolean("mine")
        val chosen=selected.contains(m.getString("id"))
        val outer=LinearLayout(ctx).apply {
            gravity=if(mine) Gravity.END else Gravity.START
            setPadding(dp(12),dp(5),dp(12),dp(5))
        }
        val bubble=LinearLayout(ctx).apply {
            orientation=LinearLayout.VERTICAL
            background=panel(if(chosen)"#94D0EB" else if(mine)"#CFF3E6" else "#FFFFFF")
            setPadding(dp(14),dp(11),dp(14),dp(10))
        }
        val name=m.optString("name")
        val max=resources.displayMetrics.widthPixels*72/100
        if(name.isEmpty()) bubble.addView(label(m.getString("text"),17).apply { maxWidth=max })
        else {
            val thumb=m.optString("thumb")
            val image=runCatching {
                val bytes=Base64.decode(thumb,Base64.DEFAULT)
                val opt=BitmapFactory.Options().apply { inJustDecodeBounds=true }
                BitmapFactory.decodeByteArray(bytes,0,bytes.size,opt)
                if(opt.outWidth in 1..256 && opt.outHeight in 1..256)
                    BitmapFactory.decodeByteArray(bytes,0,bytes.size) else null
            }.getOrNull()
            if(image!=null) bubble.addView(ImageView(ctx).apply {
                setImageBitmap(image); adjustViewBounds=true;maxWidth=minOf(max,dp(200));maxHeight=dp(180)
            })
            else bubble.addView(label(typeOf(name),13,"#FFFFFF").apply {
                setPadding(dp(8),dp(4),dp(8),dp(4))
                background=panel(if(typeOf(name)=="Word")"#3065BF" else "#437D89",6)
            })
            bubble.addView(label(name,16).apply { maxWidth=max; setPadding(0,dp(5),0,0) })
            val action=when {
                m.has("progress") -> "传输 ${m.optInt("progress")}% · 点击取消"
                !mine && !m.has("source") -> "接收 ↓"
                mine && m.optLong("size")>104857600 -> "引用原件"
                else -> "已保存"
            }
            bubble.addView(label(android.text.format.Formatter.formatFileSize(ctx,m.optLong("size"))+"  ·  "+action,13,"#146D65"))
        }
        val who=if(mine) (if(m.optBoolean("pending")) "待投递" else "已送达") else "设备 "+m.optString("peer").take(6)
        val ts=SimpleDateFormat("MM/dd HH:mm",Locale.getDefault()).format(Date(m.optLong("time")*1000))
        bubble.addView(label((if(chosen)"✓  " else "")+"$ts   $who",11,"#526D6A").apply { setPadding(0,dp(6),0,0) })
        outer.add(bubble)
        outer
    }
}
