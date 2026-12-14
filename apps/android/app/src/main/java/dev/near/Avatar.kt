package dev.near

import android.app.Activity
import android.content.Context
import android.graphics.*
import android.net.Uri
import android.util.Base64
import android.view.Gravity
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.Toast
import java.io.ByteArrayOutputStream

private val photos=android.util.LruCache<String,Bitmap>(16)

fun Context.avatarView(value:String):ImageView = ImageView(this).apply {
    scaleType=ImageView.ScaleType.CENTER_CROP
    background=panel("#F6F8FA",6)
    clipToOutline=true
    val photo=if(value.startsWith("/9j/")) photos.get(value) ?: runCatching {
        val bytes=Base64.decode(value,Base64.DEFAULT)
        val info=BitmapFactory.Options().apply { inJustDecodeBounds=true }
        BitmapFactory.decodeByteArray(bytes,0,bytes.size,info)
        require(info.outWidth==128 && info.outHeight==128)
        BitmapFactory.decodeByteArray(bytes,0,bytes.size)?.also { photos.put(value,it) }
    }.getOrNull() else null
    if(photo!=null) setImageBitmap(photo)
    else {
        val index=value.toIntOrNull()?.takeIf { it in 0..5 } ?: 0
        setImageResource(resources.getIdentifier("ic_avatar$index","drawable",packageName))
    }
}

fun Activity.chooseAvatar(apply:(String)->Unit) {
    val dialog=SettingsDialog(this,"我的头像")
    repeat(2) { row ->
        val strip=LinearLayout(this).apply { gravity=Gravity.CENTER }
        repeat(3) { column ->
            val key=(row*3+column).toString()
            val image=avatarView(key)
            image.contentDescription=listOf("橘猫","白兔","棕熊","黑猫","熊猫","小鸭")[key.toInt()]
            image.setOnClickListener { dialog.dismiss();apply(key) }
            val size=minOf(dp(78),(window.decorView.width-dp(104))/3)
            strip.addView(image,LinearLayout.LayoutParams(size,size).apply {
                setMargins(dp(3),0,dp(3),0)
            })
        }
        dialog.put(strip,6)
    }
    dialog.option("从相册选择") { pickAttachment(true,avatar=true) }
    dialog.show()
}

fun Activity.importAvatar(uri:Uri,apply:(String)->Unit) {
    Thread {
        val result=runCatching {
            require(uri.scheme=="content")
            val image=ImageDecoder.decodeBitmap(ImageDecoder.createSource(contentResolver,uri)) { d,info,_ ->
                val size=info.size
                val factor=minOf(1.0,1024.0/maxOf(size.width,size.height))
                d.setTargetSize(maxOf(1,(factor*size.width).toInt()),maxOf(1,(factor*size.height).toInt()))
                d.allocator=ImageDecoder.ALLOCATOR_SOFTWARE
            }
            val side=minOf(image.width,image.height)
            val left=(image.width-side)/2
            val top=(image.height-side)/2
            val target=Bitmap.createBitmap(128,128,Bitmap.Config.ARGB_8888)
            Canvas(target).apply {
                drawColor(Color.WHITE)
                drawBitmap(image,Rect(left,top,left+side,top+side),Rect(0,0,128,128),Paint(Paint.FILTER_BITMAP_FLAG))
            }
            val output=ByteArrayOutputStream()
            check(target.compress(Bitmap.CompressFormat.JPEG,85,output))
            Base64.encodeToString(output.toByteArray(),Base64.NO_WRAP)
        }
        runOnUiThread {
            if(!isDestroyed && !isFinishing) result.onSuccess(apply).onFailure {
                Toast.makeText(this,"无法读取头像，请选择其他图片",Toast.LENGTH_SHORT).show()
            }
        }
    }.start()
}
