Smart Exam Seating Planner Using Parallel Computing
====================================================

Course: Parallel and Distributed Computing (PDC)
Group:  Jawad Ahmed Qureshi, Asad Latif

Compile
-------
    g++ -O2 -fopenmp main.cpp -o planner.exe

Do not forget -fopenmp. Without it the program still compiles,
but OpenMP quietly does nothing and everything runs on one thread.

Run
---
    .\planner.exe
        Seats the small sample in data/, prints every room as a
        grid, checks the rules, and writes output/seating_plan.csv
        and output/unassigned.csv.

    .\planner.exe --generate-large
        Writes a large synthetic dataset into data_large/ :
        7200 students, 30 rooms, 480 slots (120 days x 4 slots).
        This data is generated for timing. It is not real
        university data.

    .\planner.exe data_large --benchmark
        Seats the large dataset sequentially and with OpenMP,
        three runs each, and reports the best time, the speedup
        and the efficiency. It also checks that the parallel plan
        is seat-for-seat identical to the sequential one and that
        no slot breaks a rule. Results go to
        output/benchmark_results.csv.

    .\planner.exe data_large --scaling
        The same dataset on 1, 2 and 4 threads, so the report can
        show how the speedup grows and where it flattens out.
        Results go to output/scaling_results.csv.

Input files
-----------
    students.csv : roll_no,department,semester,section
    rooms.csv    : room_id,rows,cols
    slots.csv    : slot_id,day,time,department,semester,section,subject

One line of slots.csv is one class giving an exam. Lines that
share a slot_id belong to the same slot.

Seating rules
-------------
1. A room holds only one department in a slot.
2. Students of the same semester and section never sit beside
   each other or in front of / behind each other.
3. Rooms are handed out in turns, one per department per round,
   so a later department cannot be left without a room.
4. If nobody is allowed to sit on a seat, the seat stays empty.
   Students who cannot be seated are reported in
   output/unassigned.csv instead of being hidden.

Why the parallelism is over slots, not seats
--------------------------------------------
A seat depends on the seat to its left and the seat above it, so
the seats inside a room must be filled in order. Slots do not
depend on each other at all. Each thread takes a whole slot,
reads the same students and rooms, and writes only its own
result, so there is no shared writing, no race condition and no
lock. schedule(dynamic) lets a thread that finishes early take
the next slot.

Timing
------
Only the seating is timed. Reading files, checking the rules and
writing CSVs are outside the timing, otherwise the benchmark
would be measuring the disk instead of the algorithm. Speedup is
sequential time divided by parallel time, and efficiency is
speedup divided by the number of threads.

The sample in data/ has two slots and is far too small for a
timing, because it finishes before the threads have started.
That is why the large generated dataset exists.

Limitations
-----------
Rooms are ordinary rectangular grids. The program does not build
the exam timetable, does not check attendance, and cannot
guarantee that cheating is impossible. If a department has too
few classes in a slot, or there are too few rooms, perfect
seating may be impossible; the program then seats who it can and
reports the rest.
