package dev.near

import android.app.*
import android.content.Intent
import android.graphics.BitmapFactory
import android.os.*
import android.service.quicksettings.TileService
import android.view.WindowManager
import android.widget.ImageView
import android.widget.Toast
import moe.shizuku.server.IShizukuService
import rikka.shizuku.Shizuku
import kotlin.concurrent.thread

class ScreenshotTile:TileService() {
    @Suppress("DEPRECATION")
    override fun onClick() {
        if (isLocked) return unlockAndRun { launch() }
        launch()
    }

    private fun launch() {
        val intent=Intent(this,ScreenshotActivity::class.java)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
        if (Build.VERSION.SDK_INT>=34)
            startActivityAndCollapse(PendingIntent.getActivity(this,0,intent,PendingIntent.FLAG_IMMUTABLE))
        else startActivityAndCollapse(intent)
    }
}

class ScreenshotActivity:Activity() {
    private var started=false
    private var panel:SettingsDialog?=null
    private val permission=Shizuku.OnRequestPermissionResultListener { code,result ->
        if(code==42) stopWith(if(result==0) "已授权，请再次点互传截图" else "未授权，已取消截图")
    }

    override fun onCreate(state:Bundle?) {
        super.onCreate(state)
        if(state!=null) finish()
    }

    override fun onWindowFocusChanged(focus:Boolean) {
        super.onWindowFocusChanged(focus)
        if(!focus || started || isFinishing) return
        started=true
        // Allow the notification shade to finish collapsing before taking one frame.
        window.decorView.postDelayed({
            if(isDestroyed || isFinishing) return@postDelayed
            if(!hasWindowFocus() || getSystemService(KeyguardManager::class.java).isKeyguardLocked)
                return@postDelayed finish()
            runCatching {
                when {
                    !Shizuku.pingBinder() || Shizuku.getUid()!=2000 ->
                        stopWith("请先通过无线调试启动 Shizuku")
                    Shizuku.checkSelfPermission()!=0 -> {
                        Shizuku.addRequestPermissionResultListener(permission)
                        Shizuku.requestPermission(42)
                    }
                    else -> capture()
                }
            }.onFailure { stopWith("请检查 Shizuku 服务和授权") }
        },600)
    }

    private fun stopWith(message:String) {
        Toast.makeText(this,message,Toast.LENGTH_LONG).show()
        finish()
    }

    private fun capture() = thread(name="single-screenshot") {
        val bytes=runCatching {
            val service=IShizukuService.Stub.asInterface(Shizuku.getBinder())
            val process=service.newProcess(arrayOf("/system/bin/screencap","-p"),null,null)
            try {
                val png=ParcelFileDescriptor.AutoCloseInputStream(process.inputStream).use { it.readBytes() }
                check(process.waitFor()==0)
                png
            } finally { runCatching { process.destroy() } }
        }.getOrNull()
        val bitmap=bytes?.let { BitmapFactory.decodeByteArray(it,0,it.size,BitmapFactory.Options().apply { inSampleSize=2 }) }
        runOnUiThread {
            if(isFinishing || isDestroyed) return@runOnUiThread
            if(bitmap==null) return@runOnUiThread stopWith("截图失败，请检查 Shizuku")
            val dialog=SettingsDialog(this,"发送截图")
            panel=dialog
            dialog.window?.addFlags(WindowManager.LayoutParams.FLAG_SECURE)
            dialog.put(ImageView(this).apply {
                adjustViewBounds=true
                maxHeight=resources.displayMetrics.heightPixels/2
                setImageBitmap(bitmap)
            })
            dialog.put(label("发给所有在线设备，离线时暂存",13,"#526674"),10)
            dialog.put(pill("发送") {
                dialog.dismiss()
                startActivity(Intent(this,MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                thread(name="send-screenshot") {
                    runCatching { Attachments(applicationContext,Native.get(this)).postScreenshot(bytes) }
                        .onFailure { runOnUiThread { stopWith("截图发送失败") } }
                }
            },12)
            dialog.option("取消") {}
            dialog.setOnDismissListener { finish() }
            dialog.show()
        }
    }

    override fun onDestroy() {
        Shizuku.removeRequestPermissionResultListener(permission)
        panel?.dismiss()
        super.onDestroy()
    }
}
