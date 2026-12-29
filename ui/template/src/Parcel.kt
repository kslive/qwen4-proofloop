package lab.q4.transit
data class Parcel(val id:Int,val title:String,val line:String,val active:Boolean)
val parcels=listOf(
 Parcel(0,"Север","Аметист · 04",false),
 Parcel(1,"Пихта","Лазурь · 16",true),
 Parcel(2,"Кварц","Гранит · 27",true),
 Parcel(3,"Река","Кобальт · 31",false),
 Parcel(4,"Орбита","Маяк · 08",true),
 Parcel(5,"Мост","Берег · 17",false),
 Parcel(6,"Ветер","Арка · 15",true))
fun shown(filter:Int)=parcels.filter{ filter==0 || it.active==(filter==2) }
