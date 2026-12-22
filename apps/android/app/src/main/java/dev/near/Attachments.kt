package dev.near

import android.content.*
import android.graphics.*
import android.net.Uri
import android.provider.DocumentsContract
import android.provider.OpenableColumns
import android.util.Base64
import java.io.*
import org.json.JSONObject as Msg

class Attachments(private val ctx: Context, private val native: Native) {
    private val resolver = ctx.contentResolver
    private fun thumb(uri: Uri): String {
        if (resolver.getType(uri)?.startsWith("image/") != true) return ""
        return thumbnail(ImageDecoder.createSource(resolver,uri))
    }

    fun postScreenshot(bytes:ByteArray) {
        val file=File.createTempFile("import-", ".tmp",ctx.cacheDir)
        try {
            file.writeBytes(bytes)
            val msg=Msg().put("op","post").put("name","Screenshot-${System.currentTimeMillis()}.png")
                .put("size",bytes.size).put("source",file.path)
                .put("thumb",thumbnail(ImageDecoder.createSource(java.nio.ByteBuffer.wrap(bytes))))
            native.submit(msg,file)
        } catch(e:Exception) { file.delete(); throw e }
    }

    private fun thumbnail(source:ImageDecoder.Source):String {
        val bitmap = ImageDecoder.decodeBitmap(source) { d, info, _ ->
            val size = maxOf(info.size.width,info.size.height)
            d.setTargetSampleSize(maxOf(1,(size+255)/256))
            d.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
        }
        return ByteArrayOutputStream().use {
            bitmap.compress(Bitmap.CompressFormat.JPEG,78,it)
            bitmap.recycle()
            if (it.size() > 65536) "" else Base64.encodeToString(it.toByteArray(), Base64.NO_WRAP)
        }
    }
    fun add(uri: Uri) {
        val info = resolver.query(uri,arrayOf(OpenableColumns.DISPLAY_NAME,OpenableColumns.SIZE),null,null,null)?.use {
            require(it.moveToFirst() && !it.isNull(1)) { "文件大小未知，请先保存到本地" }
            it.getString(0) to it.getLong(1)
        } ?: error("无法读取文件")
        val (name,size) = info
        require(size >= 0 && !name.contains('/') && !name.contains('\\'))
        val msg = Msg().put("op","post").put("size",size).put("name",name)
        msg.put("thumb",runCatching { thumb(uri) }.getOrDefault(""))
        if (size <= 104857600L) {
            val temp = File.createTempFile("import-", ".tmp",ctx.cacheDir)
            try {
                resolver.openInputStream(uri)!!.use { input ->
                    temp.outputStream().use { out ->
                        val buf = ByteArray(262144)
                        var left = size
                        while (left > 0) {
                            val n = input.read(buf,0,minOf(buf.size.toLong(),left).toInt())
                            require(n > 0)
                            out.write(buf,0,n)
                            left -= n
                        }
                        require(input.read() == -1)
                    }
                }
                native.submit(msg.put("source",temp.path), temp)
            } catch (e: Exception) { temp.delete(); throw e }
        } else {
            resolver.takePersistableUriPermission(uri,Intent.FLAG_GRANT_READ_URI_PERMISSION)
            require(resolver.openFileDescriptor(uri,"r")?.use { it.statSize == size } == true) {
                "该位置无法长期引用大文件，请选择本地文件"
            }
            native.submit(msg.put("source",uri.toString()))
        }
    }
    fun export(tree: Uri,m: Msg) {
        val dir = DocumentsContract.buildDocumentUriUsingTree(tree,DocumentsContract.getTreeDocumentId(tree))
        val name = m.optString("name")
        val source = m.optString("source")
        val stream = when {
            name.isEmpty() -> m.getString("text").byteInputStream()
            source.isEmpty() -> error("请先接收")
            source.startsWith("content://") -> resolver.openInputStream(Uri.parse(source))!!
            else -> File(source).inputStream()
        }
        stream.use { input ->
            val dest = DocumentsContract.createDocument(resolver,dir,
                if(name.isEmpty()) "text/plain" else "application/octet-stream",
                name.ifEmpty { m.getString("id").take(8)+".txt" }) ?: error("目录不可写")
            try { resolver.openOutputStream(dest)!!.use { input.copyTo(it,262144) } }
            catch (e: Exception) { runCatching { DocumentsContract.deleteDocument(resolver,dest) }; throw e }
        }
    }
}
