SMART EXAM SEATING PLANNER - LABS KAHAN APPLY HAIN
==================================================

Producer-consumer (Lab 07) jaan boojh kar nahi dala, kyun ke is
project mein koi shared queue nahi hai. Baqi labs is tarah apply hain:

Lab 01 - Threads
  Program shuru mein OpenMP threads ki tadaad dikhata hai, aur slots
  threads ki team mein process hote hain.

Lab 02 - Sequential vs Parallel
  Command: .\planner.exe data_large --benchmark
  Sequential aur parallel time, speedup aur efficiency milti hai.

Lab 03 - Scheduling
  Normal run schedule(dynamic) use karta hai.
  Command: .\planner.exe data_large --schedules
  Static, dynamic aur guided ka time compare hota hai, aur teeno ka
  jawab same check hota hai.

Lab 04 - Data Sharing, Reduction, default(none)
  Main parallel loop mein default(none) ke saath shared variables
  saaf likhe hain. Benchmark mein seated, unassigned aur violations
  ginne ke liye reduction use hota hai.

Lab 05 - Sections aur Tasks
  Teen CSV files parallel sections se parhi jati hain, har section
  ek file. Slots ko tasks se chalane ke liye:
  Command: .\planner.exe --tasks
  Is mein single, task aur taskwait use hote hain. Jawab normal run
  jaisa hi aata hai.

Lab 06 - Scheduling parameter change
  --schedules mein sirf schedule badalta hai, baqi sab wohi rehta hai.
  --scaling mein thread count badalta hai.

Lab 07 - Producer-Consumer
  Apply nahi kiya. Project mein shared queue nahi hai, har thread
  sirf apne plans[i] mein likhta hai, is liye critical ya queue ki
  zaroorat nahi. Zabardasti dalne se project complex ho jata.

Lab 08 - Scaling
  Command: .\planner.exe data_large --scaling
  1, 2 aur 4 threads par time, speedup, efficiency aur same-answer
  check milta hai. Har test teen dafa chalti hai.


DEMO KI TARTIB (ma'am ke samne)
------------------------------
1. g++ -O2 -fopenmp main.cpp -o planner.exe
2. .\planner.exe
3. .\planner.exe --tasks
4. .\planner.exe data_large --benchmark
5. .\planner.exe data_large --schedules
6. .\planner.exe data_large --scaling
