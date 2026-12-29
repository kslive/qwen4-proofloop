package lab.q4.transit
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.widget.*
import android.content.Context
import android.view.View
val paper=Color.parseColor("#F2F5FA")
val ink=Color.parseColor("#13223D")
val muted=Color.parseColor("#4A607F")
val blue=Color.parseColor("#214DAB")
val tint=Color.parseColor("#E2EBFD")
val white=Color.WHITE
fun Context.dp(v:Int)=(v*resources.displayMetrics.density+0.5).toInt()
fun Context.pill(bg:Int,r:Int)=GradientDrawable().apply{setColor(bg);cornerRadius=dp(r).toFloat()}
fun Context.label(key:Int,s:String,sp:Float,c:Int=ink,b:Boolean=false)=TextView(this).apply{
 id=key;text=s;textSize=sp;setTextColor(c);includeFontPadding=false
 if(b)setTypeface(Typeface.DEFAULT,Typeface.BOLD)
}
fun Context.pane(row:Boolean=false)=LinearLayout(this).apply{orientation=if(row)LinearLayout.HORIZONTAL else LinearLayout.VERTICAL}
fun Context.action(key:Int,s:String,active:Boolean,fn:()->Unit)=label(key,s,15f,if(active)white else blue,true).apply{
 background=pill(if(active) blue else tint,14)
 gravity=Gravity.CENTER;minHeight=dp(52);setPadding(dp(9),dp(10),dp(9),dp(10))
 isFocusable=true;setOnClickListener{fn()}
}
fun LinearLayout.add(v:View,top:Int=0,height:Int=-2,weight:Float=0f,gap:Int=0){
 val lp=LinearLayout.LayoutParams(if(weight>0)0 else -1,if(height>0)context.dp(height) else height,weight)
 lp.topMargin=context.dp(top);lp.leftMargin=context.dp(gap);addView(v,lp)
}
