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

fun Activity.showPhoto(message:JSONObject, io:Executor, failure:()->Unit) {
    val dialog=Dialog(this,android.R.style.Theme_Material_NoActionBar_Fullscreen)
    val photo=ImageView(dialog.context).apply {
        setBackgroundColor(Color.BLACK)
        scaleType=ImageView.ScaleType.FIT_CENTER
        contentDescription=message.optString("name")
        setOnClickListener { dialog.dismiss() }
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
                else { dialog.dismiss(); failure() }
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
