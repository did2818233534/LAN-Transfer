package dev.near

import android.app.Activity
import android.net.Uri
import android.provider.OpenableColumns
import android.text.format.Formatter
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.Toast
import java.util.concurrent.Executor

/** An external ACTION_VIEW offers a file. Import only on an explicit tap. */
class IncomingFile(private val host:Activity, private val io:Executor, private val files:Attachments) {
    private var dialog:SettingsDialog?=null

    fun cancel() {
        dialog?.dismiss()
        dialog=null
    }

    fun open(uri:Uri?) = with(host) {
        cancel()
        if (uri==null || uri.scheme!="content" || uri.authority.isNullOrBlank() ||
            uri.authority=="$packageName.files") {
            Toast.makeText(this,"无法打开此文件",Toast.LENGTH_SHORT).show()
            return@with
        }
        val panel=SettingsDialog(this,"发送文件")
        dialog=panel
        panel.setOnDismissListener { if(dialog===panel) dialog=null }
        val title=label("正在读取文件信息…",16)
        val detail=label("",13,"#607482")
        panel.put(title,4)
        panel.put(detail,8)
        val send=pill("发送") {
            panel.dismiss()
            io.execute {
                val result=runCatching { files.add(uri) }
                runOnUiThread {
                    if(!isDestroyed && !isFinishing && result.isFailure) {
                        Toast.makeText(host,"文件不可用，请从系统文件管理器重新选择",Toast.LENGTH_LONG).show()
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
                contentResolver.query(uri,columns,null,null,null)?.use {
                    require(it.moveToFirst() && !it.isNull(1))
                    it.getString(0) to it.getLong(1)
                }
            }.getOrNull()
            runOnUiThread {
                if(dialog!==panel || !panel.isShowing || isFinishing || isDestroyed) return@runOnUiThread
                if(info==null || info.first.isNullOrBlank() || info.second<0) {
                    title.text="无法读取文件信息"
                    detail.text="请从系统文件管理器重新选择"
                    send.text="选择文件"
                    send.setOnClickListener { panel.dismiss();pickAttachment(false,systemOnly=true) }
                } else {
                    title.text=info.first
                    detail.text=Formatter.formatFileSize(host,info.second)+" · 发给所有在线设备，离线时暂存"
                }
                send.alpha=1f
                send.isEnabled=true
            }
        }
    }
}
