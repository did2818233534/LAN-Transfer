package dev.near

import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.widget.LinearLayout
import android.widget.ListView

/** The controls stay outside the scrolling rows so they never cover a message. */
class RangeSelection(private val chat: ListView, private val messages: ChatAdapter) {
    private val ctx = chat.context
    private val edges = listOf(true,false).map { top ->
        LinearLayout(ctx).apply {
            gravity = Gravity.CENTER
            visibility = View.GONE
            val line = {
                View(ctx).apply {
                    background = GradientDrawable().apply {
                        shape = GradientDrawable.LINE
                        setStroke(ctx.dp(1),Color.parseColor("#75B8AD"),ctx.dp(4).toFloat(),ctx.dp(4).toFloat())
                    }
                    minimumHeight = ctx.dp(4)
                }
            }
            add(line(),1f)
            add(ctx.label(if(top) "↓  选择到这里" else "↑  选择到这里",14,"#086958").apply {
                gravity = Gravity.CENTER
                minHeight = ctx.dp(42)
                setPadding(ctx.dp(16),0,ctx.dp(16),0)
                setOnClickListener {
                    val range = interval(top) ?: return@setOnClickListener
                    for (i in range) messages.selected.add(messages.rows[i].getString("id"))
                    messages.notifyDataSetChanged()
                    update()
                }
            })
            add(line(),1f)
        }
    }

    fun attach(root: LinearLayout) {
        root.addView(edges[0])
        root.addView(chat,LinearLayout.LayoutParams(-1,0,1f))
        root.addView(edges[1])
        chat.setOnScrollChangeListener { _,_,_,_,_ -> update() }
        chat.addOnLayoutChangeListener { _,_,_,_,_,_,_,_,_ -> update() }
    }

    private fun interval(top:Boolean):IntRange? {
        if (messages.selected.isEmpty()) return null
        val children = if(top) 0 until chat.childCount else chat.childCount-1 downTo 0
        val edge = children.firstOrNull {
            val row = chat.getChildAt(it)
            row.bottom > chat.paddingTop && row.top < chat.height-chat.paddingBottom
        } ?: return null
        val target = chat.firstVisiblePosition + edge
        fun selected(i:Int) = messages.rows[i].getString("id") in messages.selected
        if (target !in messages.rows.indices || selected(target)) return null
        val candidates = if(top) target+1 until messages.count else target-1 downTo 0
        val anchor = candidates.firstOrNull(::selected) ?: return null
        return minOf(anchor,target)..maxOf(anchor,target)
    }

    fun update() {
        edges.forEachIndexed { i,bar ->
            bar.visibility = when {
                messages.selected.isEmpty() || messages.count < 2 -> View.GONE
                interval(i==0) == null -> View.INVISIBLE
                else -> View.VISIBLE
            }
        }
    }
}
