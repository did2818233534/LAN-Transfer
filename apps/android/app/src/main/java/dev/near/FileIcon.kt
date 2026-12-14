package dev.near

import android.content.Context
import android.graphics.*
import android.view.View

class FileIcon(ctx: Context, name: String) : View(ctx) {
    private val ext = name.substringAfterLast('.', "FILE").uppercase()
    private val mark = when (ext) {
        "DOC","DOCX","DOCM","DOT","DOTX","RTF","ODT" -> "W"
        "XLS","XLSX","XLSM","CSV","ODS" -> "X"
        "PPT","PPTX","PPTM","ODP" -> "P"
        "7Z","ZIP","RAR","TAR","GZ","XZ","BZ2" -> "archive"
        "MP3","WAV","FLAC","AAC","OGG","M4A","OPUS","WMA","AMR","MID" -> "audio"
        "MP4","MOV","AVI","MKV","WEBM","M4V","3GP","MPEG","WMV","FLV","TS" -> "video"
        "PNG","JPG","JPEG","GIF","SVG","WEBP","BMP","HEIC","AVIF","TIFF","ICO" -> "image"
        else -> ext.take(4)
    }
    private val tint = Color.parseColor(when (mark) {
        "W" -> "#2466cf"
        "X" -> "#148456"
        "P" -> "#cf552e"
        "PDF" -> "#db4144"
        "archive" -> "#356df5"
        "audio" -> "#8553ce"
        "video" -> "#bf467b"
        "image" -> "#16867e"
        else -> "#517699"
    })
    private val brush = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.DEFAULT_BOLD
        textSize = if (mark.length == 1) 23f else if (mark.length > 3) 10f else 13f
    }
    private val page = Path().apply {
        moveTo(5f,0f); lineTo(26f,0f); lineTo(40f,14f); lineTo(40f,45f)
        quadTo(40f,50f,35f,50f); lineTo(5f,50f); quadTo(0f,50f,0f,45f)
        lineTo(0f,5f); quadTo(0f,0f,5f,0f); close()
    }
    private val fold = Path().apply {
        moveTo(26f,0f); lineTo(40f,14f); lineTo(30f,14f); quadTo(26f,14f,26f,10f); close()
    }
    private val symbol = Path().apply {
        when (mark) {
            "video" -> { moveTo(15f,20f); lineTo(29f,29f); lineTo(15f,38f); close() }
            "audio" -> {
                addOval(12f,30f,22f,38f,Path.Direction.CW)
                addRect(19f,19f,22f,34f,Path.Direction.CW)
                moveTo(21f,19f); lineTo(29f,22f); lineTo(29f,26f); lineTo(21f,23f); close()
            }
            "image" -> {
                addCircle(25f,22f,3f,Path.Direction.CW)
                moveTo(7f,37f); lineTo(16f,24f); lineTo(23f,32f); lineTo(27f,28f); lineTo(34f,37f); close()
            }
        }
    }
    override fun onDraw(canvas: Canvas) = with(canvas) {
        save()
        scale(width/40f,height/50f)
        brush.color = tint
        drawPath(page,brush)
        brush.color = 0x44000000
        drawPath(fold,brush)
        brush.color = Color.WHITE
        when {
            mark == "archive" -> {
                drawRoundRect(11f,19f,29f,40f,2f,2f,brush)
                brush.color = tint
                repeat(5) {
                    val x = 17f + (it%2)*3
                    drawRect(x,21f+it*2,x+3,23f+it*2,brush)
                }
                drawRect(17f,31f,23f,38f,brush)
                brush.color = Color.WHITE
                drawRect(19f,33f,21f,36f,brush)
            }
            !symbol.isEmpty -> drawPath(symbol,brush)
            else -> drawText(mark,20f,29f-(brush.ascent()+brush.descent())/2,brush)
        }
        restore()
    }
}

class DownloadButton(ctx: Context) : View(ctx) {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val arrow = Path().apply {
        moveTo(16f,8f); lineTo(16f,23f)
        moveTo(10f,17f); lineTo(16f,23f); lineTo(22f,17f)
    }
    override fun drawableStateChanged() { super.drawableStateChanged(); invalidate() }
    override fun onDraw(canvas:Canvas) = with(canvas) {
        save()
        translate(width/2f,height/2f)
        val scale = minOf(width,height)*0.6f/32f
        scale(scale,scale)
        translate(-16f,-16f)
        paint.style = Paint.Style.FILL
        paint.color = Color.argb(if(isPressed) 220 else 145,15,24,35)
        drawCircle(16f,16f,15f,paint)
        paint.style = Paint.Style.STROKE
        paint.strokeWidth = 1.25f
        paint.color = Color.argb(210,255,255,255)
        drawCircle(16f,16f,15f,paint)
        paint.strokeWidth = 2.1f
        paint.color = Color.WHITE
        drawPath(arrow,paint)
        restore()
    }
}
