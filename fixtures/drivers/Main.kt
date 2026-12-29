fun main() {
 generateSequence(::readLine).forEach { line ->
  val response = simulate(line.split('\t'))
  println("!"+response.joinToString("") { "\t"+it })
 }
}
