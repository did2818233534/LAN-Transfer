package dev.near

import android.app.Activity
import android.content.*
import android.database.MatrixCursor
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.OpenableColumns
import android.webkit.MimeTypeMap
import java.io.File
import java.io.FileNotFoundException
import org.json.JSONObject

private fun mime(name: String) = MimeTypeMap.getSingleton()
    .getMimeTypeFromExtension(name.substringAfterLast('.', "").lowercase())

private fun Activity.attachmentUri(message: JSONObject): Uri {
    val name = message.getString("name")
    val source = message.getString("source")
    val uri = if (source.startsWith("content://")) Uri.parse(source) else {
        check(File(source).isFile)
        Uri.Builder().scheme("content").authority("$packageName.files")
            .appendPath(message.getString("id")).appendPath(name).build()
    }
    contentResolver.openFileDescriptor(uri, "r")?.close() ?: error("文件不可读")
    return uri
}

fun Activity.sharePhoto(message: JSONObject) {
    val uri=attachmentUri(message)
    val send=Intent(Intent.ACTION_SEND).apply {
        type=contentResolver.getType(uri)?.takeIf { it.startsWith("image/") } ?: "image/*"
        putExtra(Intent.EXTRA_STREAM,uri)
        clipData=ClipData.newUri(contentResolver,message.getString("name"),uri)
        addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
    }
    startActivity(Intent.createChooser(send,"分享图片").apply {
        putExtra(Intent.EXTRA_EXCLUDE_COMPONENTS,arrayOf(ComponentName(this@sharePhoto,MainActivity::class.java)))
    })
}

fun Activity.openAttachment(message: JSONObject) {
    val name = message.getString("name")
    val uri = attachmentUri(message)
    val view = Intent(Intent.ACTION_VIEW).apply {
        setDataAndType(uri, mime(name) ?: contentResolver.getType(uri) ?: "*/*")
        addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        clipData = ClipData.newUri(contentResolver, name, uri)
    }
    startActivity(Intent.createChooser(view, "选择打开方式").apply {
        putExtra(Intent.EXTRA_EXCLUDE_COMPONENTS,arrayOf(ComponentName(this@openAttachment,MainActivity::class.java)))
    })
}

// Only the ID selects a file. The original filename is display metadata.
class DownloadProvider : ContentProvider() {
    override fun onCreate() = true
    private fun resolve(uri: Uri): File {
        val app = requireNotNull(context)
        if (uri.scheme != "content" || uri.authority != app.packageName + ".files")
            throw FileNotFoundException("Invalid file authority")
        val parts = uri.pathSegments
        if (parts.size != 2 || !parts[0].matches(Regex("[0-9a-f]{32}")))
            throw FileNotFoundException()
        val root = File(app.filesDir, "download").canonicalFile
        val file = File(root, parts[0])
        if (!file.isFile || file.canonicalFile != file) throw FileNotFoundException("File unavailable")
        return file
    }
    override fun getType(uri: Uri) = mime(uri.lastPathSegment.orEmpty()) ?: "application/octet-stream"
    override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
        if (mode != "r") throw FileNotFoundException()
        return ParcelFileDescriptor.open(resolve(uri), ParcelFileDescriptor.MODE_READ_ONLY)
    }
    override fun query(uri: Uri, projection: Array<out String>?, selection: String?,
                       selectionArgs: Array<out String>?, sortOrder: String?): MatrixCursor {
        val file = resolve(uri)
        val columns = projection ?: arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE)
        return MatrixCursor(columns).apply {
            val row = newRow()
            for (column in columns) row.add(when (column) {
                OpenableColumns.SIZE -> file.length()
                OpenableColumns.DISPLAY_NAME -> uri.lastPathSegment
                "mime_type" -> getType(uri)
                else -> null
            })
        }
    }
    override fun insert(uri: Uri, values: ContentValues?): Uri? = throw UnsupportedOperationException()
    override fun update(uri: Uri, values: ContentValues?, selection: String?, args: Array<out String>?) = 0
    override fun delete(uri: Uri, selection: String?, args: Array<out String>?) = 0
}
