package lab.q4.transit
import android.graphics.Rect
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import android.graphics.drawable.GradientDrawable
import org.json.JSONObject
import org.json.JSONArray
import java.io.File

// A read-only layout witness for this lab build. No call leaves the emulator.
fun MainActivity.writeMetrics(root:View){
 val nodes=JSONArray()
 fun walk(v:View) {
   val r=Rect();val loc=IntArray(2);v.getLocationOnScreen(loc)
   if(!v.getGlobalVisibleRect(r)||v.visibility!=View.VISIBLE)return
   if(v.id!=View.NO_ID||v is TextView){
    val n=JSONObject()
    n.put("id",if(v.id==View.NO_ID)"" else resources.getResourceEntryName(v.id))
    n.put("tap",v.isClickable);n.put("selected",v.isSelected)
    n.put("rect",JSONArray(listOf(loc[0],loc[1],loc[0]+v.width,loc[1]+v.height)))
    n.put("shown",JSONArray(listOf(r.left,r.top,r.right,r.bottom)))
    if(v is TextView){
      val l=v.layout
      n.put("ellipsis",l!=null&&(0 until l.lineCount).any{l.getEllipsisCount(it)>0})
      n.put("cropped",l!=null&&v.height>0&&l.height+v.compoundPaddingTop+v.compoundPaddingBottom>v.height+1)
      if(l!=null){
       n.put("lines",l.lineCount)
       n.put("brokenWord",(1 until l.lineCount).any{
         val i=l.getLineStart(it)
         i>0&&i<v.text.length&&v.text[i-1].isLetterOrDigit()&&v.text[i].isLetterOrDigit()
       })
      }
      n.put("fg",v.currentTextColor);n.put("text",v.text.toString())
    }
    (v.background as? GradientDrawable)?.color?.let{n.put("bg",it.defaultColor)}
    nodes.put(n)
   }
   if(v is ViewGroup)for(i in 0 until v.childCount)walk(v.getChildAt(i))
 }
 walk(root)
 val frame=JSONObject().put("density",resources.displayMetrics.density.toDouble()).put("font",resources.configuration.fontScale.toDouble()).put("nodes",nodes)
 val f=File(filesDir,"pending");f.writeText(frame.toString());f.renameTo(File(filesDir,"frame.json"))
}
