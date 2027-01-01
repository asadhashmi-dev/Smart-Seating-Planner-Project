PROJECT CODE AASAAN ALFAZ MEIN
==============================

Poora program sirf 5 kaam karta hai:
1. CSV files se students, rooms aur exam slots parhta hai.
2. Har slot ke liye seating plan banaata hai.
3. Plan check karta hai ke rules toote to nahi.
4. Plan screen par dikhata hai aur CSV file mein likhta hai.
5. Benchmark, schedules aur scaling se speed naapta hai.

Har function ka matlab:
-----------------------
Student, Room, ExamGroup, Slot
  Ye sirf data rakhne walay dabbe (struct) hain.
  Student mein roll number, department, semester, section hai.
  Room mein room id, rows aur cols hain.
  Slot ek exam time hai, maslan Day 1, 09:00-11:00.

splitLine()
  Ek CSV line ko comma se tor kar alag alag hisso mein karta hai.

readCsvLines()
  CSV file kholta hai, pehli heading wali line chhor deta hai,
  aur baqi lines wapas deta hai.

readStudents(), readRooms(), readSlots()
  Ye teenon apni apni CSV file parh kar list banaate hain.
  main() mein ye teenon Lab 05 ke sections se ek saath chalte hain.

studentsOf()
  Ek class ke saaray students nikaal kar deta hai.
  Maslan CS 7-A ke saaray students.

sameClass()
  Batata hai ke do students ek hi class ke hain ya nahi.
  Same class matlab same semester aur same section.

makePlanForOneSlot()  <-- SAB SE AHEM FUNCTION
  Ye sirf EK slot ka plan banaata hai.
  Pehle har department ki har class ki waiting line banaata hai.
  Phir rooms baari baari har department ko deta hai.
  Room ko left se right aur top se bottom bharta hai.
  Har seat par woh class chunta hai jo left aur upper student se
  match na kare, aur jis ke sab se zyada students baqi hon.
  Agar koi student reh jaye to woh unassigned list mein jata hai.
  Ye function bahar ki koi cheez nahi badalta. Isi liye bohat se
  slots ek saath parallel chal sakte hain.

validateSlotPlan()
  Tayyar plan ko dobara check karta hai:
  - koi student ghalat department ke room mein to nahi?
  - koi roll number do dafa to nahi aaya?
  - same class walay students saath saath to nahi baithe?
  Agar list khaali hai to plan sahi hai.

printSlotPlan()
  Plan ko screen par room ki shakl mein dikhata hai.
  Khaali seat par ----- likha aata hai.

runSequential()   [Lab 02]
  Ek thread saaray slots ek ek kar ke karta hai.

runParallel()     [Lab 01, 03, 04]
  Threads ki team slots baant leti hai.
  schedule(dynamic) matlab jo thread farigh ho, agla slot utha le.
  Har thread sirf apni plans[i] jagah par likhta hai,
  is liye race condition nahi hoti aur lock ki zaroorat nahi.

runTasks()        [Lab 05]
  Wohi kaam tasks se hota hai.
  Ek thread har slot ka ek task banaata hai, baqi threads karte hain.
  taskwait sab ke khatam honay ka intezaar karta hai.

samePlans()
  Do jawabon ko seat by seat mila kar dekhta hai.
  Parallel chalne se jawab nahi badalna chahiye, sirf time badle.

writeReports()
  seating_plan.csv aur unassigned.csv files likhta hai.

runBenchmark()    [Lab 02, 04, 08]
  Sequential aur parallel dono teen teen dafa chalata hai.
  Speedup aur efficiency nikaalta hai.
  Reduction se seated, unassigned aur galtiyan ginta hai.

runScaling()      [Lab 08, 06]
  Wohi data 1, 2 aur 4 threads par chalata hai.
  Is se pata chalta hai ke zyada threads se kitna faida hua,
  aur faida kahan ruk gaya.

runSchedules()    [Lab 03, 06]
  Wohi data static, dynamic aur guided se chalata hai.
  Jawab teeno ka ek jaisa hona chahiye, sirf time badlega.

main()
  User ki command parhta hai, files load karta hai,
  phir sahi function chala deta hai.


VIVA KE LIYE EK JUMLA
---------------------
Hum ne seats ko parallel nahi kiya, slots ko parallel kiya hai,
kyun ke seat apne left aur upper student par depend karti hai,
lekin slots ek doosray par depend nahi karte.
