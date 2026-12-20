package dev.near

import android.app.Activity
import android.app.Dialog
import android.content.ContentValues
import android.content.Context
import android.graphics.Color
import android.graphics.ImageDecoder
import android.net.Uri
import android.provider.MediaStore.Images.Media
import android.webkit.MimeTypeMap
import android.widget.ImageView
import android.widget.LinearLayout
import android.view.Gravity
import android.view.Window
import org.json.JSONObject
import java.io.File
import java.util.concurrent.Executor

fun JSONObject.isPhoto() = has("source") && (optString("thumb").isNotEmpty() ||
    MimeTypeMap.getSingleton().getMimeTypeFromExtension(optString("name").substringAfterLast('.').lowercase())
        ?.startsWith("image/") == true)

private fun JSONObject.photoUri(): Uri {
    val path=getString("source")
    return if (path.startsWith("content://")) Uri.parse(path) else Uri.fromFile(File(path))
}

fun Activity.savePhotoAsync(message:JSONObject, io:Executor, notify:(String)->Unit) {
    io.execute {
        runCatching { applicationContext.savePhoto(message) }
            .onSuccess { notify("已保存到相册") }.onFailure { notify("保存图片失败") }
    }
}

private fun Activity.photoActions(message:JSONObject, io:Executor, notify:(String)->Unit) {
    val menu=Dialog(this)
    menu.requestWindowFeature(Window.FEATURE_NO_TITLE)
    val body=LinearLayout(this).apply {
        orientation=LinearLayout.VERTICAL
        setPadding(dp(8),dp(8),dp(8),dp(8))
    }
    fun option(title:String,icon:String,action:()->Unit) {
        body.addView(label(title,16).apply {
            gravity=Gravity.CENTER_VERTICAL
            setPadding(dp(16),0,dp(16),0)
            val glyph=getDrawable(resources.getIdentifier("ic_$icon","drawable",packageName))!!.mutate()
            glyph.setTint(tone("#284450"))
            glyph.setBounds(0,0,dp(22),dp(22))
            setCompoundDrawablesRelative(glyph,null,null,null)
            compoundDrawablePadding=dp(14)
            background=android.graphics.drawable.RippleDrawable(
                android.content.res.ColorStateList.valueOf(0x222B8279),panel("#FFFFFF",12),null)
            setOnClickListener { menu.dismiss(); action() }
        },-1,dp(54))
    }
    option("分享","forward") {
        runCatching { sharePhoto(message) }.onFailure { notify("无法分享图片") }
    }
    option("保存到相册","photo") { savePhotoAsync(message,io,notify) }
    menu.setContentView(body)
    menu.window?.apply {
        setBackgroundDrawable(panel("#FFFFFF",18).apply { setStroke(1,tone("#CAD6DE")) })
        setGravity(Gravity.BOTTOM)
        attributes=attributes.apply { y=dp(16) }
    }
    menu.setCanceledOnTouchOutside(true)
    menu.show()
    menu.window?.setLayout(minOf(dp(400),window.decorView.width-dp(32)),-2)
}

fun Activity.showPhoto(message:JSONObject, io:Executor, notify:(String)->Unit) {
    val dialog=Dialog(this,android.R.style.Theme_Material_NoActionBar_Fullscreen)
    val photo=ImageView(dialog.context).apply {
        setBackgroundColor(Color.BLACK)
        scaleType=ImageView.ScaleType.FIT_CENTER
        contentDescription=message.optString("name")
        setOnClickListener { dialog.dismiss() }
        setOnLongClickListener {
            photoActions(message,io,notify)
            true
        }
    }
    dialog.setContentView(photo)
    dialog.show()
    io.execute {
        val bitmap=runCatching {
            ImageDecoder.decodeBitmap(ImageDecoder.createSource(contentResolver,message.photoUri())) { decoder,info,_ ->
                val side=maxOf(info.size.width,info.size.height)
                decoder.setTargetSampleSize(1+(side-1)/3072)
            }
        }.getOrNull()
        runOnUiThread {
            if (!isDestroyed && dialog.isShowing) {
                if (bitmap!=null) photo.setImageBitmap(bitmap)
                else { dialog.dismiss(); notify("无法查看图片") }
            }
        }
    }
}

fun Context.savePhoto(message:JSONObject) {
    val source=message.photoUri()
    var mime=""
    ImageDecoder.decodeBitmap(ImageDecoder.createSource(contentResolver,source)) { decoder,info,_ ->
        mime=info.mimeType
        decoder.setTargetSize(1,1)
    }.recycle()
    require(mime.startsWith("image/"))
    val values=ContentValues().apply {
        put(Media.DISPLAY_NAME,message.getString("name"))
        put(Media.MIME_TYPE,mime)
        put(Media.RELATIVE_PATH,"Pictures/互传")
        put(Media.IS_PENDING,1)
    }
    val dest=checkNotNull(contentResolver.insert(Media.EXTERNAL_CONTENT_URI,values))
    try {
        contentResolver.openInputStream(source)!!.use { input ->
            contentResolver.openOutputStream(dest)!!.use { output ->
                check(input.copyTo(output)==message.getLong("size"))
            }
        }
        values.clear()
        values.put(Media.IS_PENDING,0)
        check(contentResolver.update(dest,values,null,null)==1)
    } catch(e:Exception) {
        contentResolver.delete(dest,null,null)
        throw e
    }
}
