package dev.near

import android.app.Activity
import android.content.Context
import android.os.Build
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.text.InputType
import android.view.WindowManager
import android.widget.EditText
import io.github.muntashirakon.adb.AbsAdbConnectionManager
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.security.KeyPairGenerator
import java.security.KeyStore
import java.security.PrivateKey
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

private const val alias="near-local-adb"
private class Client:AbsAdbConnectionManager() {
    private val store=KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
    init {
        setApi(Build.VERSION.SDK_INT)
        setTimeout(5,TimeUnit.SECONDS)
        if(!store.containsAlias(alias)) {
            val spec=KeyGenParameterSpec.Builder(alias,KeyProperties.PURPOSE_SIGN)
                .setKeySize(2048)
                .setDigests("NONE","SHA-256","SHA-384","SHA-512")
                // Conscrypt applies TLS signature padding before delegating to AndroidKeyStore.
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setSignaturePaddings("PKCS1","PSS").build()
            KeyPairGenerator.getInstance("RSA","AndroidKeyStore").apply {
                initialize(spec)
                generateKeyPair()
            }
        }
    }
    override fun getDeviceName()="Near"
    override fun getPrivateKey()=store.getKey(alias,null) as PrivateKey
    override fun getCertificate()=store.getCertificate(alias)
}

object LocalAdb {
    private fun prefs(c:Context)=c.getSharedPreferences("local-adb",0)
    fun port(c:Context)=prefs(c).getInt("port",0)
    fun configure(c:Context,port:Int,pairPort:Int?,code:String) {
        val client=Client()
        if(pairPort!=null) check(client.pair(pairPort,code))
        try {
            check(client.connect(port))
            prefs(c).edit().putInt("port",port).apply()
        } finally { client.disconnect() }
    }

    fun screenshot(c:Context):ByteArray {
        val port=port(c)
        require(port>0)
        val client=Client()
        try {
            check(client.connect(port))
            return client.openStream("exec:screencap -p").use { stream ->
                val input=stream.openInputStream()
                val out=ByteArrayOutputStream()
                val buffer=ByteArray(65536)
                // ADB may signal end of stream with a close instead of EOF.
                while(true) {
                    val n=try { input.read(buffer) } catch(e:IOException) {
                        if(!stream.isClosed) throw e
                        break
                    }
                    if(n<0) break
                    require(out.size()+n<=64*1024*1024)
                    out.write(buffer,0,n)
                }
                out.toByteArray().also { png ->
                    require(png.size>12 && String(png,png.size-8,4,Charsets.US_ASCII)=="IEND")
                }
            }
        } finally { client.disconnect() }
    }
}

fun Activity.adbSettings() {
    val dialog=SettingsDialog(this,"无线 ADB 截图")
    dialog.window?.addFlags(WindowManager.LayoutParams.FLAG_SECURE)
    dialog.put(label("仅连接本机。请分屏打开系统「无线调试」，保持配对码弹窗开启。已配对时只需填写主页的连接端口。",14,"#526674"))
    fun field(title:String,secret:Boolean=false)=EditText(this).apply {
        hint=title
        inputType=InputType.TYPE_CLASS_NUMBER or (if(secret) InputType.TYPE_NUMBER_VARIATION_PASSWORD else 0)
        isSaveEnabled=false
        setTextColor(tone("#203943"))
        setHintTextColor(tone("#607482"))
        textSize=16f
        dialog.put(this,6)
    }
    val connection=field("连接端口（无线调试主页）")
    LocalAdb.port(this).takeIf { it>0 }?.let { connection.setText(it.toString()) }
    val pairing=field("配对端口（配对弹窗）")
    val password=field("六位配对码",true)
    val status=label("连接后，在下拉快捷设置中添加「互传截图」。每次点击截一张，确认后发送。",14,"#526674")
    dialog.put(status,10)
    lateinit var submit:android.view.View
    submit=pill("配对或连接") {
        val port=connection.text.toString().toIntOrNull()
        val pp=pairing.text.toString().toIntOrNull()
        val code=password.text.toString()
        if(port==null || port !in 1..65535) {
            status.text="请填写有效的连接端口"
        } else if((pairing.text.isNotEmpty() || code.isNotEmpty()) &&
            (pp==null || pp !in 1..65535 || pp==port || code.length!=6)) {
            status.text="请核对配对端口和六位配对码，两个端口不同"
        } else {
            submit.isEnabled=false
            status.text="正在连接本机…"
            password.text.clear()
            thread(name="adb-pair") {
                val result=runCatching { LocalAdb.configure(applicationContext,port,pp,code) }
                runOnUiThread {
                    if(!dialog.isShowing) return@runOnUiThread
                    submit.isEnabled=true
                    status.text=if(result.isSuccess) {
                        pairing.text.clear()
                        "连接成功，请使用快捷设置中的「互传截图」。"
                    } else "连接失败，请检查无线调试是否开启、连接端口和配对码是否有效。"
                }
            }
        }
    }
    dialog.put(submit,12)
    dialog.option("关闭") {}
    dialog.show()
}
