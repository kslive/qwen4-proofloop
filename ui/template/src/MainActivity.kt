package lab.q4.transit
import android.app.Activity
import android.os.Bundle
import android.view.*
import android.widget.*
import android.text.TextUtils
import android.text.InputType
import android.graphics.Color
import android.view.inputmethod.InputMethodManager

class MainActivity:Activity(){
 private val store by lazy { getSharedPreferences("traces",MODE_PRIVATE) }
 private var filter=0
 private var selected=-1
 private var counter=0
 private val keys= intArrayOf(R.id.card_0,R.id.card_1,R.id.card_2,R.id.card_3,R.id.card_4,R.id.card_5,R.id.card_6)
 private val plantFaults=LAB_FAULTS
 override fun onCreate(saved:Bundle?){
  super.onCreate(saved)
  window.statusBarColor=paper;window.navigationBarColor=paper
  window.decorView.systemUiVisibility=View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR or View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR
  render()
 }
 override fun onBackPressed(){if(selected!=-1){selected=-1;render()}else super.onBackPressed()}
 private fun render(){
  val root=pane().apply{id=R.id.screen;setBackgroundColor(paper)}
  root.setOnApplyWindowInsetsListener {v,p->
   v.setPadding(dp(18),maxOf(dp(24),p.systemWindowInsetTop)+dp(12),dp(18),maxOf(dp(12),p.systemWindowInsetBottom)+dp(8));p
  }
  selected.let { id ->
   if(id<0)queue(root) else details(root,parcels[id])
  }
  setContentView(root)
  val run=++counter
  val record=Runnable { if(counter==run&&root.isAttachedToWindow)writeMetrics(root) }
  fun afterMotion() {
   root.removeCallbacks(record)
   root.postDelayed(record,100)
  }
  root.viewTreeObserver.addOnGlobalLayoutListener { afterMotion() }
  root.viewTreeObserver.addOnScrollChangedListener { afterMotion() }
  root.requestApplyInsets()
 }
 private fun queue(root:LinearLayout){
  val rows=shown(filter)
  root.add(label(R.id.subtitle,"ПУНКТИР    /    ОТПРАВЛЕНИЯ",12f,blue,true))
  root.add(label(R.id.heading,"Маршруты",30f,ink,true),9)
  root.add(label(R.id.summary,"На сегодня   ·   "+rows.size+" из "+parcels.size,15f,muted),4)
  val tabs=pane(true).apply{id=R.id.navigation;isBaselineAligned=false}
  listOf("Все","Ожидают","В пути").forEachIndexed{i,t->
    val key=intArrayOf(R.id.filter_any,R.id.filter_waiting,R.id.filter_sent)[i]
    val b=action(key,t,i==filter){filter=i;render()}
    b.isSelected=i==filter
    if(plantFaults){b.maxLines=1;b.ellipsize=TextUtils.TruncateAt.END}
    if(plantFaults)tabs.add(b,0,40,if(i==1)1.3f else 1f,if(i==0)0 else 6)
    else {
      b.minWidth=dp(48)
      val lp=LinearLayout.LayoutParams(-2,-2,1f)
      lp.leftMargin=if(i==0)0 else dp(6)
      tabs.addView(b,lp)
    }
  }
  val required=(0 until tabs.childCount).sumOf { j ->
     val v=tabs.getChildAt(j) as TextView
     maxOf(dp(48),kotlin.math.ceil(v.paint.measureText(v.text.toString()).toDouble()).toInt()+v.paddingLeft+v.paddingRight+2)
  }+dp(12)
  if(!plantFaults&&required>resources.displayMetrics.widthPixels-dp(36)){
    tabs.orientation=LinearLayout.VERTICAL
    for(j in 0 until tabs.childCount){
     tabs.getChildAt(j).layoutParams=LinearLayout.LayoutParams(-1,-2).apply{topMargin=if(j==0)0 else dp(4)}
    }
  }
  root.add(tabs,20)
  val list=pane().apply{id=R.id.list}
  for(p in rows){
    val item=pane().apply{
     id=keys[p.id];background=pill(white,17);setPadding(dp(17),dp(14),dp(16),dp(14))
     isFocusable=true;setOnClickListener{selected=p.id;render()}
    }
    item.add(label(View.NO_ID,p.title,20f,ink,true))
    item.add(label(View.NO_ID,p.line+"   ·   "+if(p.active)"В пути" else "Ожидает",14f,muted),5)
    val raw=store.getString("note"+p.id,"").orEmpty()
    if(raw.isNotEmpty())item.add(label(View.NO_ID,raw,15f,blue,true),6)
    list.add(item,10)
  }
  root.add(ScrollView(this).apply{addView(list)},6,0).also{
   val v=root.getChildAt(root.childCount-1)
   v.layoutParams=(v.layoutParams as LinearLayout.LayoutParams).apply{weight=1f}
  }
 }
 private fun details(root:LinearLayout,p:Parcel){
  val back=action(R.id.back,"Назад к маршрутам",false){selected=-1;render()}
  root.add(back)
  val panel=pane().apply{id=R.id.form}
  val scroll=ScrollView(this).apply{addView(panel)}
  root.addView(scroll,LinearLayout.LayoutParams(-1,0,1f))
  panel.add(label(R.id.heading,p.title,30f,ink,true),22)
  panel.add(label(R.id.route,p.line,17f,muted),5)
  panel.add(label(R.id.status,if(p.active)"Посылка в пути" else "Ожидает отправки",15f,blue,true),8)
  val heading=label(R.id.note_hint,"Комментарий для получателя",17f,ink,true)
  if(plantFaults){heading.maxLines=1;heading.ellipsize=TextUtils.TruncateAt.END}
  panel.add(heading,26)
  val field=EditText(this).apply{
    id=R.id.note
    inputType=InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
    setSingleLine(true);minHeight=dp(58);background=pill(white,12)
    setPadding(dp(13),dp(10),dp(13),dp(10));textSize=18f;setTextColor(ink)
    hint="Введите текст";setHintTextColor(muted);setText(store.getString("note"+p.id,""))
  }
  panel.add(field,8)
  val status=label(R.id.saved,"",15f,muted)
  val save=action(R.id.save,"Сохранить",true){
    store.edit().putString("note"+p.id,field.text.toString().trim()).putInt("writes"+p.id,store.getInt("writes"+p.id,0)+1).commit()
    (getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(field.windowToken,0)
    field.clearFocus();status.text="Сохранено"
  }
  panel.add(save,16,if(plantFaults)39 else -2)
  panel.add(status,12)
 }
}
