package dev.near

import android.app.*
import android.os.Bundle
import android.view.*
import android.widget.*
import android.content.*
import android.graphics.Color

import java.util.concurrent.Executors
import org.json.JSONObject as Msg

class MainActivity: Activity() {
    private var currentAppearance=0
    private val pairing by lazy { Pairing(this,native) }
    private val native by lazy { Native.get(this) }
    private val files by lazy { Attachments(applicationContext,native) }
    private val incoming by lazy { IncomingFile(this,io,files) }
    private val adapter by lazy { ChatAdapter(this) { id -> send("get",id) } }
    private val io=Executors.newSingleThreadExecutor()
    private var popup: PopupWindow? = null
    private lateinit var status:TextView
    private lateinit var chat:ListView
    private var pendingView:ChatPosition?=null
    private lateinit var ranges:RangeSelection
    private lateinit var tools:LinearLayout
    private lateinit var attachments:AttachmentPanel
    private lateinit var compose:LinearLayout
    private lateinit var older:TextView
    private var exports=listOf<Msg>()
    private fun toast(s:String) = runOnUiThread { Toast.makeText(this,s,Toast.LENGTH_SHORT).show() }
    private fun send(op:String,id:String="") = native.submit(Msg().put("op",op).put("id",id))
    private fun bar()=LinearLayout(this).apply {
        gravity=Gravity.CENTER_VERTICAL
        setBackgroundColor(tone("#FFFFFF"))
        setPadding(dp(10),dp(8),dp(10),dp(8))
    }
    override fun onCreate(state:Bundle?) {
        currentAppearance=appearance
        if (darkMode) setTheme(android.R.style.Theme_Material_NoActionBar)
        super.onCreate(state)
        val root=LinearLayout(this).apply {
            orientation=LinearLayout.VERTICAL
            setBackgroundColor(tone("#F1F5F8"))
            setOnApplyWindowInsetsListener { v,w ->
                v.setPadding(maxOf(v.paddingLeft,w.systemWindowInsetLeft),w.systemWindowInsetTop,maxOf(v.paddingRight,w.systemWindowInsetRight),w.systemWindowInsetBottom);w
            }
        }
        status=label("",15,"#203943").apply { setTypeface(typeface,1) }
        val dot=View(this)
        val connect=pill("配对") {
            if(native.last?.optBoolean("active")==true) send("stop") else pairing.connect()
        }
        connect.background=panel("#E4F5EF",12)
        connect.setTextColor(tone("#086958"))
        root.addView(bar().apply {
            setPadding(dp(18),dp(8),dp(8),dp(8))
            addView(dot,LinearLayout.LayoutParams(dp(10),dp(10)))
            add(status,1f,10)
            add(connect,gap=6)
            add(control("settings","设置") { attachments.close()
                startActivity(Intent(this@MainActivity,SettingsActivity::class.java)) },gap=6)
        })
        fun rule() = root.addView(View(this).apply {
            setBackgroundColor(tone("#DBE3EA"))
        },LinearLayout.LayoutParams(-1,dp(1)))
        rule()
        older=label("查看更早的消息",13).apply {
            gravity=Gravity.CENTER;visibility=View.GONE;setOnClickListener { send("older") }
        }
        root.addView(older)
        chat=ListView(this).apply {
            divider=null;adapter=this@MainActivity.adapter
            setPadding(0,dp(5),0,dp(5))
            clipToPadding=false
            selector=android.graphics.drawable.ColorDrawable(Color.TRANSPARENT)
            setOnItemLongClickListener { _,row,i,_ ->
                if (this@MainActivity.adapter.selected.isNotEmpty()) toggle(i)
                else showActions(row.tag as View,this@MainActivity.adapter.rows[i])
                true
            }
            setOnItemClickListener { _,_,i,_ ->
                val m=this@MainActivity.adapter.rows[i]
                when {
                    this@MainActivity.adapter.selected.isNotEmpty() -> toggle(i)
                    m.has("progress") -> send("cancel",m.getString("id"))
                    m.optString("name").isEmpty() -> {
                        getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("互传",m.optString("text")))
                        toast("文本已复制")
                    }
                    !m.has("source") -> toast("请先点右侧下载")
                    m.isPhoto() -> showPhoto(m,io) { toast("无法查看图片") }
                    else -> runCatching { openAttachment(m) }.onFailure { toast("文件不可用或没有可用的应用") }
                }
            }
        }
        ranges=RangeSelection(chat,adapter)
        ranges.attach(root)
        rule()
        tools=bar().apply {
            add(pill("转发"){ multi("forward") })
            add(pill("另存为"){ exports=chosen();export() },gap=6)
            add(pill("删除"){ AlertDialog.Builder(this@MainActivity).setMessage("删除本机所选消息及私有副本？")
                .setPositiveButton("删除"){_,_->multi("delete")}.setNegativeButton("取消",null).show() },gap=6)
            add(pill("完成"){ clear() },gap=6);visibility=View.GONE
        }
        root.addView(tools)
        val text=EditText(this).apply {
            id=android.R.id.input
            setTextColor(tone("#203943"))
            setHintTextColor(tone("#728391"))
            hint="输入消息"
            textSize=16f
            minHeight=dp(44)
            maxLines=5
            background=panel("#F6F8FA").apply { setStroke(dp(1),tone("#CED9E1")) }
            setPadding(dp(12),dp(8),dp(12),dp(8))
        }
        compose=bar().apply {
            add(control("attach","添加附件") { attachments.toggle() })
            add(text,1f,8)
            add(control("send","发送"){
                val s=text.text.toString()
                if(s.isNotEmpty() && s.toByteArray().size<=65536) {
                    native.submit(Msg().put("op","post").put("text",s));text.setText("")
                } else toast("请输入 64 KiB 以内的消息")
            },gap=8)
        }
        root.addView(compose)
        attachments=AttachmentPanel(this)
        root.addView(attachments)
        text.setOnTouchListener { _,event ->
            if (event.actionMasked == MotionEvent.ACTION_DOWN) attachments.close()
            false
        }
        chat.setOnTouchListener { _,event ->
            if (event.actionMasked == MotionEvent.ACTION_DOWN) attachments.close()
            false
        }
        root.addOnLayoutChangeListener { view,l,_,r,_,oldL,_,oldR,_ ->
            if (r-l != oldR-oldL) {
                val inset = maxOf(0, (r-l-dp(920))/2)
                view.setPadding(inset,view.paddingTop,inset,view.paddingBottom)
                adapter.notifyDataSetChanged()
            }
        }
        setContentView(root)
        if (android.os.Build.VERSION.SDK_INT >= 33) registerBack()
        native.display={
            dot.background=panel(when {
                it.optInt("online")>0 -> "#10A47C"
                it.optBoolean("active") -> "#D69621"
                else -> "#92A0AB"
            },5)
            connect.text=when {
                !it.optBoolean("active") -> "配对"
                it.optString("peer").isEmpty() -> "取消"
                else -> "断开"
            }
            render(it)
        }
        pendingView=state?.let { ChatPosition.read(it) }
        native.last?.let { native.display?.invoke(it) }
        val external=state==null && intent.action==Intent.ACTION_VIEW
        if (!native.startupHandled) {
            native.startupHandled = true
            if (!external || pairing.saved) pairing.connect() else native.startupHandled=false
        }
        if (external) receiveIntent(intent)
    }
    override fun onNewIntent(intent:Intent) {
        super.onNewIntent(intent)
        if (intent.action==Intent.ACTION_VIEW) receiveIntent(intent)
    }
    private fun receiveIntent(request:Intent) {
        resetExit()
        popup?.dismiss()
        attachments.close()
        setIntent(Intent(this,MainActivity::class.java))
        incoming.open(request.data)
    }
    private var exitUntil = 0L
    private var exitHint: Toast? = null

    @android.annotation.TargetApi(33)
    private fun registerBack() {
        onBackInvokedDispatcher.registerOnBackInvokedCallback(
            android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT
        ) { handleBack() }
    }

    @Deprecated("Legacy Android back key")
    override fun onBackPressed() = handleBack()

    private fun resetExit() {
        exitUntil = 0L
        exitHint?.cancel()
        exitHint = null
    }

    override fun dispatchTouchEvent(event: MotionEvent): Boolean {
        if (event.actionMasked == MotionEvent.ACTION_DOWN) resetExit()
        return super.dispatchTouchEvent(event)
    }

    override fun onResume() {
        super.onResume()
        if (currentAppearance!=appearance) recreate()
    }

    override fun onSaveInstanceState(out:Bundle) {
        (pendingView ?: ChatPosition.capture(chat,adapter))?.save(out)
        super.onSaveInstanceState(out)
    }

    override fun onPause() {
        resetExit()
        super.onPause()
    }

    private fun handleBack() {
        if (isFinishing) return
        val now = android.os.SystemClock.elapsedRealtime()
        val confirmed = now < exitUntil
        resetExit()
        when {
            popup?.isShowing == true -> popup?.dismiss()
            attachments.visibility == View.VISIBLE -> attachments.close()
            adapter.selected.isNotEmpty() -> clear()
            confirmed -> {
                native.display = null
                native.shutdown()
                finishAndRemoveTask()
            }
            else -> {
                exitUntil = now + 2000L
                exitHint = Toast.makeText(this,"再按一次退出互传",Toast.LENGTH_SHORT)
                exitHint?.show()
            }
        }
    }

    private fun showActions(anchor:View, message:Msg) {
        popup?.dismiss()
        val id=message.getString("id")
        popup=messageMenu(anchor,message) { op ->
            val index=adapter.rows.indexOfFirst { it.optString("id")==id }
            if(index<0) return@messageMenu
            val current=adapter.rows[index]
            when(op) {
                "multi" -> toggle(index)
                "copy" -> {
                    getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("互传",current.optString("text")))
                    toast("文本已复制")
                }
                "photo" -> io.execute {
                    runCatching { applicationContext.savePhoto(current) }
                        .onSuccess { toast("已保存到相册") }.onFailure { toast("保存图片失败") }
                }
                "open" -> runCatching { openAttachment(current) }.onFailure { toast("文件不可用") }
                "save" -> { exports=listOf(current);export() }
                "delete" -> AlertDialog.Builder(this).setMessage("删除本机消息及私有副本？")
                    .setPositiveButton("删除"){_,_->send(op,id)}.setNegativeButton("取消",null).show()
                else -> send(op,id)
            }
        }
    }
    private fun render(m:Msg) {
        status.text=m.optString("status")
        val a=m.optJSONArray("rows")?:return
        chat.keepScreenOn=m.optBoolean("active")
        val previousLast=adapter.rows.lastOrNull()?.optString("id")
        val follow=adapter.selected.isEmpty() && !chat.canScrollVertically(1)
        val delta=a.length()-adapter.count
        val position=pendingView ?: ChatPosition.capture(chat,adapter)
        adapter.names=m.optJSONObject("names") ?: Msg()
        adapter.avatars=m.optJSONObject("avatars") ?: Msg()
        adapter.rows.clear()
        for(i in 0 until a.length())adapter.rows.add(a.getJSONObject(i))
        older.visibility=if(m.optBoolean("older"))View.VISIBLE else View.GONE
        val restoring=pendingView!=null && adapter.count>0
        if(restoring) {
            val ids=adapter.rows.mapTo(hashSetOf()) { it.getString("id") }
            adapter.selected.addAll(pendingView!!.selected.filter { it in ids })
            pendingView=null
            refreshSelection()
        } else adapter.notifyDataSetChanged()
        chat.post { ranges.update() }
        val last=adapter.rows.lastOrNull()?.optString("id")
        when {
            adapter.count==0 -> return
            restoring -> position?.restore(chat,adapter)
            previousLast==null || (follow && previousLast!=last) -> chat.setSelection(adapter.count-1)
            delta!=0 || previousLast!=last -> position?.restore(chat,adapter)
        }
    }
    private fun toggle(i:Int){
        val id=adapter.rows[i].getString("id")
        if(!adapter.selected.add(id))adapter.selected.remove(id)
        refreshSelection()
    }
    private fun refreshSelection() {
        val show=adapter.selected.isNotEmpty()
        tools.visibility=if(show)View.VISIBLE else View.GONE
        compose.visibility=if(show)View.GONE else View.VISIBLE
        ranges.update()
        adapter.notifyDataSetChanged()
    }
    private fun chosen()=adapter.rows.filter { adapter.selected.contains(it.getString("id")) }
    private fun clear(){
        adapter.selected.clear();tools.visibility=View.GONE;compose.visibility=View.VISIBLE
        ranges.update()
        adapter.notifyDataSetChanged()
    }
    private fun multi(op:String){ chosen().forEach { send(op,it.getString("id")) };clear() }
    private fun export(){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra(Intent.EXTRA_LOCAL_ONLY,true),2)}
    override fun onActivityResult(code:Int,result:Int,data:Intent?) {
        super.onActivityResult(code,result,data)
        if(result!=RESULT_OK||data==null)return
        if(code==1 || code==3){
            val batch=data.clipData
            val uris=if(batch==null)listOfNotNull(data.data) else (0 until batch.itemCount).map { batch.getItemAt(it).uri }
            io.execute {
                var retry=false
                for (uri in uris.distinct()) {
                    try {
                        if (uri.scheme!="content") throw SecurityException()
                        files.add(uri)
                    } catch (_:SecurityException) {
                        retry=true
                    } catch (e:Exception) { toast(e.message?:"读取失败") }
                }
                if (retry) runOnUiThread {
                    if (!isFinishing && !isDestroyed) {
                        if (code==1) {
                            toast("部分文件缺少读取权限，请重新选择这些文件")
                            pickAttachment(false,systemOnly=true)
                        } else toast("无法读取，请选择本地文件")
                    }
                }
            }
        } else if(code==2) {
            val tree=data.data?:return
            val todo=exports;clear()
            io.execute {
                val failed=todo.filter { runCatching { files.export(tree,it) }.isFailure }
                toast("已导出 ${todo.size-failed.size} 项"+if(failed.isEmpty())"" else "，失败或未接收 ${failed.size} 项")
            }
        }
    }
    override fun onDestroy() { incoming.cancel();popup?.dismiss();native.display=null;io.shutdown();super.onDestroy() }
}
