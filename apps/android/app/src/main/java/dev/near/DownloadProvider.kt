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

fun Activity.openAttachment(message: JSONObject) {
    val name = message.getString("name")
    val source = message.getString("source")
    val uri = if (source.startsWith("content://")) Uri.parse(source) else {
        check(File(source).isFile)
        Uri.Builder().scheme("content").authority("$packageName.files")
            .appendPath(message.getString("id")).appendPath(name).build()
    }
    val view = Intent(Intent.ACTION_VIEW).apply {
        setDataAndType(uri, mime(name) ?: contentResolver.getType(uri) ?: "*/*")
        addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        clipData = ClipData.newRawUri(name, uri)
    }
    startActivity(Intent.createChooser(view, "选择打开方式"))
}

// Only the ID selects a file. The original filename is display metadata.
class DownloadProvider : ContentProvider() {
    override fun onCreate() = true
    private fun resolve(uri: Uri): File {
        val parts = uri.pathSegments
        if (parts.size != 2 || !parts[0].matches(Regex("[0-9a-f]{32}")))
            throw FileNotFoundException()
        val file = File(context!!.filesDir, "download/" + parts[0])
        if (!file.isFile || file.canonicalFile != file.absoluteFile) throw FileNotFoundException()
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
        val supported = listOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE)
        val columns = projection?.filter { it in supported } ?: supported
        return MatrixCursor(columns.toTypedArray()).apply {
            val row = newRow()
            for (column in columns)
                row.add(if (column == OpenableColumns.SIZE) file.length() else uri.lastPathSegment)
        }
    }
    override fun insert(uri: Uri, values: ContentValues?): Uri? = throw UnsupportedOperationException()
    override fun update(uri: Uri, values: ContentValues?, selection: String?, args: Array<out String>?) = 0
    override fun delete(uri: Uri, selection: String?, args: Array<out String>?) = 0
}
