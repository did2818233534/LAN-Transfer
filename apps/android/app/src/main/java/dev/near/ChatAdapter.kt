package dev.near

import android.content.Context
import android.graphics.*
import android.graphics.drawable.GradientDrawable
import android.util.Base64
import android.view.*
import android.widget.*
import org.json.JSONObject as Msg

fun Context.dp(n:Int) = (resources.displayMetrics.density*n).toInt()
fun Context.panel(color:String,radius:Int=14) = GradientDrawable().also {
    it.cornerRadius = dp(radius).toFloat()
    it.setColor(tone(color))
}
fun Context.label(s:String,sp:Int=15,c:String="#203943") = TextView(this).apply {
    text = s
    textSize = sp.toFloat()
    setTextColor(if(c=="#FFFFFF") Color.WHITE else tone(c))
}
fun Context.pill(s:String,click:()->Unit) = label(s,14,"#FFFFFF").apply {
    gravity=Gravity.CENTER
    background=panel("#087E70",12)
    setPadding(dp(13),dp(11),dp(13),dp(11))
    setOnClickListener { click() }
}
fun LinearLayout.add(v:View,weight:Float=0f,gap:Int=0) {
    addView(v,LinearLayout.LayoutParams(if(weight>0)0 else -2,-2,weight).apply { leftMargin=context.dp(gap) })
}
private fun shorten(text:String, paint:Paint, width:Float):String {
    if (paint.measureText(text) <= width) return text
    val breaks = android.icu.text.BreakIterator.getCharacterInstance().apply { setText(text) }
    val stem = text.lastIndexOf('.').takeIf { it > 0 } ?: text.length
    var start = stem
    repeat(5) { if (start > 0) start = breaks.preceding(start) }
    while (start < text.length && paint.measureText("..." + text.substring(start)) > width)
        start = breaks.following(start)
    val tail = "..." + text.substring(start)
    val count = paint.breakText(text.take(start),true,maxOf(0f,width-paint.measureText(tail)),null)
    return text.take(if (breaks.isBoundary(count)) count else breaks.preceding(count)) + tail
}

class ChatAdapter(val ctx: Context, private val download: (String) -> Unit): BaseAdapter() {
    var names=Msg()
    var avatars=Msg()
    val rows=mutableListOf<Msg>()
    val selected=mutableSetOf<String>()
    override fun getCount() = rows.size
    override fun getItem(i:Int) = rows[i]
    override fun getItemId(i:Int) = i.toLong()
    override fun getView(i:Int,old:View?,parent:ViewGroup): View = with(ctx) {
        val m=rows[i]
        val mine=m.optBoolean("mine")
        val chosen=selected.contains(m.getString("id"))
        val available = (parent.width.takeIf { it > 0 } ?: resources.displayMetrics.widthPixels) -
            parent.paddingLeft - parent.paddingRight
        val outer=LinearLayout(ctx).apply {
            orientation=LinearLayout.VERTICAL
            gravity=if(mine) Gravity.END else Gravity.START
            setPadding(dp(12),dp(5),dp(12),dp(5))
        }
        val name=m.optString("name")
        val bubble=LinearLayout(ctx).apply {
            gravity=Gravity.CENTER_VERTICAL
            background=panel(if(mine && name.isEmpty())"#D7F5EB" else "#FFFFFF",12).apply {
                setStroke(dp(if(chosen) 2 else 1),tone(
                    if(chosen)"#16896F" else if(mine && name.isEmpty())"#A7DECB" else "#CED9E1"))
            }
            setPadding(dp(10),dp(9),dp(10),dp(9))
        }
        val pending = !mine && name.isNotEmpty() && !m.has("source") && !m.has("progress")
        val details = LinearLayout(ctx).apply { orientation=LinearLayout.VERTICAL }

        var cardWidth = -2
        if(name.isEmpty()) {
            details.addView(label(m.getString("text"),17).apply { maxWidth=minOf(available*72/100,dp(520)); highlightLinks() })
        } else {
            val thumb=m.optString("thumb")
            val image=runCatching {
                val bytes=Base64.decode(thumb,Base64.DEFAULT)
                val opt=BitmapFactory.Options().apply { inJustDecodeBounds=true }
                BitmapFactory.decodeByteArray(bytes,0,bytes.size,opt)
                if(opt.outWidth in 1..256 && opt.outHeight in 1..256)
                    BitmapFactory.decodeByteArray(bytes,0,bytes.size) else null
            }.getOrNull()
            val limit=available-dp(if(mine) 24 else 74)
            val iconHeight = dp(46)
            val iconWidth = iconHeight*4/5
            val gap = dp(10)
            val padding = bubble.paddingLeft + bubble.paddingRight
            val fileArea = dp(48)
            cardWidth = minOf(limit, (available*0.60f).toInt().coerceIn(dp(232),dp(268)))
            fun artwork(child:View):FrameLayout = FrameLayout(ctx).apply {
                addView(child, FrameLayout.LayoutParams(if(image==null) iconWidth else -1,
                    if(image==null) iconHeight else -1,Gravity.CENTER))
                if (pending && selected.isEmpty()) {
                    addView(DownloadButton(ctx).apply {
                        contentDescription="下载 $name"
                        setOnClickListener { download(m.getString("id")) }
                    },FrameLayout.LayoutParams(fileArea,fileArea,Gravity.CENTER))
                }
            }
            if (image != null) {
                val scale=minOf(minOf(limit-dp(24),dp(200)).toFloat()/image.width, dp(185).toFloat()/image.height)
                val w=(image.width*scale).toInt().coerceAtLeast(1)
                val h=(image.height*scale).toInt().coerceAtLeast(1)
                cardWidth=w
                bubble.background=null
                bubble.setPadding(0,0,0,0)
                bubble.outlineProvider=object:ViewOutlineProvider() {
                    override fun getOutline(view:View,outline:Outline) {
                        outline.setRoundRect(0,0,view.width,view.height,dp(12).toFloat())
                    }
                }
                bubble.clipToOutline=true
                if (chosen) bubble.foreground=GradientDrawable().apply {
                    cornerRadius=dp(12).toFloat()
                    setStroke(dp(2),tone("#16896F"))
                }
                bubble.addView(artwork(ImageView(ctx).apply {
                    setImageBitmap(image)
                    contentDescription=name
                    scaleType=ImageView.ScaleType.FIT_CENTER
                }),LinearLayout.LayoutParams(w,h))
            } else {
                val room=cardWidth-padding-fileArea-gap
                details.addView(label(name,17,"#203943").apply {
                    includeFontPadding=false
                    maxLines=2
                    val first=paint.breakText(name,true,room.toFloat()-2,null)
                    if(first in 1 until name.length) {
                        val rest=shorten(name.substring(first),paint,room.toFloat()-2)
                        text=name.take(first)+"\n"+rest
                    }
                    contentDescription=name
                })
                val size=android.text.format.Formatter.formatFileSize(ctx,m.optLong("size"))
                val extra=when {
                    m.has("progress") -> "  ·  ${m.optInt("progress")}%"
                    mine && m.optBoolean("pending") -> "  ·  待投递"
                    mine && m.optLong("size")>104857600 -> "  ·  引用原件"
                    else -> ""
                }
                val summary=label(size+extra,14,"#607482")
                summary.includeFontPadding=false
                summary.setPadding(0,dp(5),0,0)
                details.addView(summary)
                bubble.add(details,1f)
                bubble.addView(artwork(FileIcon(ctx,name)), LinearLayout.LayoutParams(fileArea,fileArea).apply {
                    leftMargin=gap
                })
            }
        }
        if (name.isEmpty()) bubble.add(details)
        val previous=if(i==0) 0L else rows[i-1].optLong("time")
        conversationTime(m.optLong("time"),previous)?.let { stamp ->
            outer.addView(label(stamp,12,"#607482").apply {
                gravity=Gravity.CENTER
                setPadding(0,dp(6),0,dp(10))
            },LinearLayout.LayoutParams(-1,-2))
        }
        val column=if(mine) outer else {
            val peer=m.optString("peer")
            val line=LinearLayout(ctx)
            line.addView(avatarView(avatars.optString(peer)),dp(40),dp(40))
            val content=LinearLayout(ctx).apply {
                orientation=LinearLayout.VERTICAL
                val sender=names.optString(peer).ifBlank { "设备 "+peer.take(6) }
                addView(label(sender,12,"#607482").apply {
                    maxLines=1
                    ellipsize=android.text.TextUtils.TruncateAt.END
                    setPadding(0,0,0,dp(4))
                })
            }
            line.add(content,1f,10)
            outer.addView(line,LinearLayout.LayoutParams(-1,-2))
            content
        }
        column.addView(bubble,LinearLayout.LayoutParams(cardWidth,-2))
        outer.tag=bubble
        if (mine && name.isEmpty() && m.optBoolean("pending"))
            outer.addView(label("待投递",12,"#607482"),LinearLayout.LayoutParams(-2,-2))
        outer
    }
}
