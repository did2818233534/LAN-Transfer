package dev.near

import android.content.Context
import android.net.Uri
import android.os.*
import org.json.JSONObject as Msg
import java.io.File

class Native private constructor(val app: Context) {
    private val worker = Handler(HandlerThread("near-io").apply { start() }.looper)
    private val ui = Handler(Looper.getMainLooper())
    private external fun create(root: ByteArray): Long
    private external fun step(handle: Long, request: ByteArray?): ByteArray?
    private external fun destroy(handle: Long)
    private var handle = 0L
    private var delay = 180L
    var startupHandled = false
    var display: ((Msg) -> Unit)? = null
    var last: Msg? = null
    private val poll = object : Runnable {
        override fun run() {
            if (handle == 0L) return
            update(null)
            worker.postDelayed(this, delay)
        }
    }
    init {
        worker.post {
            handle = create(app.filesDir.absolutePath.toByteArray())
            if (handle == 0L) publish(Msg().put("status","无法打开本机存储"))
            else poll.run()
        }
    }
    fun openSource(source: ByteArray, size: Long): Int {
        return app.contentResolver.openFileDescriptor(Uri.parse(String(source, Charsets.UTF_8)), "r")?.use {
            if (it.statSize == size) it.detachFd() else -1
        } ?: -1
    }
    private fun publish(state: Msg) {
        ui.post { last = state; display?.invoke(state) }
    }
    private fun update(cmd: Msg?) {
        val result = step(handle, cmd?.toString()?.toByteArray()) ?: return
        val state = Msg(String(result, Charsets.UTF_8))
        delay = when {
            state.optInt("online") > 0 -> 3L
            state.optBoolean("active") -> 50L
            else -> 180L
        }
        publish(state)
    }
    @Synchronized fun shutdown() {
        synchronized(Companion) {
            if (instance !== this) return
            instance = null
        }
        stopping = true
        worker.post {
            worker.removeCallbacks(poll)
            if (handle != 0L) destroy(handle)
            handle = 0L
            worker.looper.quitSafely()
        }
    }

    private var stopping = false
    @Synchronized fun submit(cmd: Msg, temp: File? = null) {
        if (stopping) {
            temp?.delete()
            return
        }
        worker.post {
            try { if (handle != 0L) update(cmd) } finally { temp?.delete() }
        }
    }
    companion object {
        init { System.loadLibrary("near") }
        private var instance: Native? = null
        @Synchronized fun get(c: Context) = instance ?: Native(c.applicationContext).also { instance = it }
    }
}
