import Foundation
while let line=readLine() {
 let data=line.components(separatedBy:"\t")
 let response=simulate(data)
 print("!" + response.map { "\t"+$0 }.joined())
}
