package dev.near

import android.app.Activity
import android.net.Uri
import android.content.Intent
import org.json.JSONObject
import android.provider.OpenableColumns
import android.text.format.Formatter
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.Toast
import java.util.concurrent.Executor

fun Intent.isIncoming() = action==Intent.ACTION_VIEW || action==Intent.ACTION_SEND ||
    action==Intent.ACTION_SEND_MULTIPLE

private data class SharedContent(val files:List<Uri>, val text:String)

@Suppress("DEPRECATION")
private fun Intent.readContent():SharedContent {
    if (action==Intent.ACTION_VIEW) return SharedContent(listOfNotNull(data),"")
    val files=linkedSetOf<Uri>()
    when (val stream=extras?.get(Intent.EXTRA_STREAM)) {
        is Uri -> files.add(stream)
        is List<*> -> stream.filterIsInstanceTo(files)
    }
    val clip=clipData
    val items=if (clip==null) emptyList() else List(clip.itemCount) { clip.getItemAt(it) }
    if (files.isEmpty()) items.mapNotNullTo(files) { it.uri }
    if (files.isEmpty()) data?.let { files.add(it) }
    val text=getCharSequenceExtra(Intent.EXTRA_TEXT)?.toString()
        ?: items.mapNotNull { it.text?.toString() }.joinToString("\n")
    return SharedContent(files.toList(),text)
}

class IncomingFile(private val host:Activity, private val io:Executor, private val files:Attachments) {
    private var dialog:SettingsDialog?=null

    fun cancel() {
        dialog?.dismiss()
        dialog=null
    }

    fun open(request:Intent) = with(host) {
        cancel()
        val content=runCatching { request.readContent() }.getOrNull()
        if (content==null || (content.files.isEmpty() && content.text.isBlank()) ||
            content.files.any { it.scheme!="content" || it.authority.isNullOrBlank() ||
                it.authority=="$packageName.files" }) {
            Toast.makeText(this,"无法读取分享内容",Toast.LENGTH_SHORT).show()
            return@with
        }
        val (uris,text)=content
        if (text.toByteArray().size>65536) {
            Toast.makeText(this,"分享文字不能超过 64 KiB",Toast.LENGTH_SHORT).show()
            return@with
        }
        val panel=SettingsDialog(this,when {
            uris.isEmpty() -> "发送文字"
            uris.size==1 -> "发送文件"
            else -> "发送 ${uris.size} 个文件"
        })
        dialog=panel
        panel.setOnDismissListener { if(dialog===panel) dialog=null }
        val title=label("正在读取文件信息…",16)
        val detail=label("",13,"#607482")
        if (text.isNotEmpty()) panel.put(label(text,16),4)
        if (uris.isNotEmpty()) panel.put(title,4)
        panel.put(detail,8)
        val send=pill("发送") {
            panel.dismiss()
            io.execute {
                if (text.isNotEmpty()) Native.get(host).submit(JSONObject().put("op","post").put("text",text))
                val failed=uris.count { runCatching { files.add(it) }.isFailure }
                if (failed==0) return@execute
                runOnUiThread {
                    if(!isDestroyed && !isFinishing) {
                        Toast.makeText(host,"有 $failed 个文件未发送，请重新选择",Toast.LENGTH_LONG).show()
                        pickAttachment(false,systemOnly=true)
                    }
                }
            }
        }
        send.isEnabled=false
        send.alpha=.45f
        panel.put(LinearLayout(this).apply {
            gravity=Gravity.CENTER_VERTICAL
            add(pill("取消"){panel.dismiss()}.apply {
                background=panel("#F6F8FA",12)
                setTextColor(tone("#284450"))
            },1f)
            add(send,1f,10)
        },20)
        panel.show()
        io.execute {
            val info=runCatching {
                val columns=arrayOf(OpenableColumns.DISPLAY_NAME,OpenableColumns.SIZE)
                uris.map { uri ->
                    contentResolver.query(uri,columns,null,null,null)?.use {
                        require(it.moveToFirst() && !it.isNull(1))
                        val name=it.getString(0)
                        val size=it.getLong(1)
                        require(!name.isNullOrBlank() && size>=0)
                        name to size
                    } ?: error("无法读取文件信息")
                }
            }.getOrNull()
            runOnUiThread {
                if(dialog!==panel || !panel.isShowing || isFinishing || isDestroyed) return@runOnUiThread
                if(info==null) {
                    title.text="无法读取文件信息"
                    detail.text="请从系统文件管理器重新选择"
                    send.text="选择文件"
                    send.setOnClickListener { panel.dismiss();pickAttachment(false,systemOnly=true) }
                } else {
                    title.text=info.joinToString("\n") { it.first }
                    val size=if (info.isEmpty()) "" else Formatter.formatFileSize(host,info.sumOf { it.second })+" · "
                    detail.text=size+"发给所有在线设备，离线时暂存"
                }
                send.alpha=1f
                send.isEnabled=true
            }
        }
    }
}
