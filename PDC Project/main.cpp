// Smart Exam Seating Planner Using Parallel Computing
//
// Commands:
//   planner.exe                         normal run
//   planner.exe --tasks                       same run, using OpenMP tasks
//   planner.exe random_large_data --benchmark sequential vs parallel
//   planner.exe random_large_data --schedules static vs dynamic vs guided
//   planner.exe random_large_data --scaling   1, 2 and 4 threads
//
// LAB MAP: search "Lab 0" in this file to find every lab.
//   Lab 01 threads            -> main(), runParallel()
//   Lab 02 sequential/parallel-> runSequential(), runBenchmark()
//   Lab 03 scheduling         -> runParallel(), runSchedules()
//   Lab 04 reduction/default  -> runParallel(), runBenchmark()
//   Lab 05 sections/tasks     -> main(), runTasks()
//   Lab 06 parameter change   -> runSchedules(), runScaling()
//   Lab 07 producer-consumer  -> NOT used. There is no shared queue
//                                in this project, so it is not needed.
//   Lab 08 scaling            -> runScaling()

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <iomanip>
#include <cstdlib>
#include <filesystem>
#include <omp.h>

using namespace std;

// ---------- Data ----------
// One struct for each CSV file. The names match the file columns.

struct Student {
    string rollNo;
    string department;   // CS, SE, ...
    int semester;
    string section;      // A, B, ...
};

struct Room {
    string id;           // R101
    int rows;
    int cols;
    int seats() const { return rows * cols; }
};

// One class giving an exam, for example CS 7-A giving PDC.
struct ExamGroup {
    string department;
    int semester;
    string section;
    string subject;
};

// One exam time, for example S1 on day 1, 09:00-11:00.
// Many classes can give an exam in the same slot.
struct Slot {
    string id;
    int day;
    string time;
    vector<ExamGroup> groups;
};

// One seat. It can also stay empty.
struct Seat {
    bool occupied = false;
    Student student;
};

// One room in one slot. A room holds only one department.
struct RoomPlan {
    Room room;
    string department;
    vector<vector<Seat>> seats;   // seats[row][col]
};

// The full answer for one slot.
struct SlotPlan {
    Slot slot;
    vector<RoomPlan> roomPlans;
    vector<Student> unassigned;   // students who got no seat
};

// ---------- Reading CSV files ----------

// Cut one line at the commas.
// "CS7A-01,CS,7,A" becomes {"CS7A-01", "CS", "7", "A"} roll no, depart, semes, sect
vector<string> splitLine(const string& line) {
    vector<string> parts;
    stringstream ss(line);
    string part;
    while (getline(ss, part, ',')) parts.push_back(part);
    return parts;
}

// Read a CSV file and return its lines. The first line is the
// heading, so we skip it.
vector<string> readCsvLines(const string& path) {
    ifstream file(path);
    if (!file) {
        cerr << "ERROR: cannot open " << path << endl;
        cerr << "Run the program from the project folder." << endl;
        exit(1);
    }

    vector<string> lines;
    string line;
    getline(file, line);   // heading line, not needed
    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

vector<Student> readStudents(const string& path) {
    vector<Student> students;
    for (const string& line : readCsvLines(path)) {
        vector<string> p = splitLine(line);
        Student s;
        s.rollNo = p[0];
        s.department = p[1];
        s.semester = stoi(p[2]);
        s.section = p[3];
        students.push_back(s);
    }
    return students;
}

vector<Room> readRooms(const string& path) {
    vector<Room> rooms;
    for (const string& line : readCsvLines(path)) {
        vector<string> p = splitLine(line);
        Room r;
        r.id = p[0];
        r.rows = stoi(p[1]);
        r.cols = stoi(p[2]);
        rooms.push_back(r);
    }
    return rooms;
}

vector<Slot> readSlots(const string& path) {
    vector<Slot> slots;
    for (const string& line : readCsvLines(path)) {
        vector<string> p = splitLine(line);

        ExamGroup g;
        g.department = p[3];
        g.semester = stoi(p[4]);
        g.section = p[5];
        g.subject = p[6];

        // Find this slot in the list. If it is new, add it first.
        int index = -1;
        for (int i = 0; i < (int)slots.size(); i++) {
            if (slots[i].id == p[0]) index = i;
        }
        if (index == -1) {
            Slot s;
            s.id = p[0];
            s.day = stoi(p[1]);
            s.time = p[2];
            slots.push_back(s);
            index = (int)slots.size() - 1;
        }
        slots[index].groups.push_back(g);
    }
    return slots;
}

// All students of one class.
vector<Student> studentsOf(const vector<Student>& students,
                           const ExamGroup& g) {
    vector<Student> result;
    for (const Student& s : students) {
        if (s.department == g.department &&
            s.semester == g.semester &&
            s.section == g.section) {
            result.push_back(s);
        }
    }
    return result;
}

// Same class means same semester and same section.
// Department is not checked, because one room has one department.
bool sameClass(const Student& a, const Student& b) {
    return a.semester == b.semester && a.section == b.section;
}

// ---------- Seating one slot ----------
// This is the main work of the project.
// It seats only ONE slot. It reads students and rooms, and it
// returns its own plan. It does not change anything outside.
// That is why many slots can run at the same time in parallel.

SlotPlan makePlanForOneSlot(const Slot& slot,
                            const vector<Student>& students,
                            const vector<Room>& rooms) {
    SlotPlan plan;
    plan.slot = slot;

    // For each department, keep one waiting line for each class.
    // "next" tells us which student in the line is still waiting.
    struct DeptWork {
        string department;
        vector<vector<Student>> queues;   // one line per class
        vector<size_t> next;              // next student in each line
        size_t remaining = 0;             // students still waiting
    };
    vector<DeptWork> work;

    for (const ExamGroup& g : slot.groups) {
        // Find this department, or add it if it is new.
        int index = -1;
        for (int i = 0; i < (int)work.size(); i++) {
            if (work[i].department == g.department) index = i;
        }
        if (index == -1) {
            DeptWork w;
            w.department = g.department;
            work.push_back(w);
            index = (int)work.size() - 1;
        }
        work[index].queues.push_back(studentsOf(students, g));
        work[index].next.push_back(0);
        work[index].remaining += work[index].queues.back().size();
    }

    size_t nextRoom = 0;   // rooms are given in file order

    // Give rooms in turns: one room to each department, then again.
    // This stops the first department from taking all the rooms.
    bool gaveRoom = true;
    while (gaveRoom && nextRoom < rooms.size()) {
        gaveRoom = false;

        for (DeptWork& d : work) {
            if (d.remaining == 0 || nextRoom >= rooms.size()) continue;
            gaveRoom = true;

            RoomPlan rp;
            rp.room = rooms[nextRoom++];
            rp.department = d.department;
            rp.seats.assign(rp.room.rows, vector<Seat>(rp.room.cols));

            // Fill the room from left to right, top to bottom.
            // So the right seat and the seat below are still empty.
            // We only need to check the LEFT seat and the UPPER seat.
            for (int r = 0; r < rp.room.rows && d.remaining > 0; r++) {
                for (int c = 0; c < rp.room.cols && d.remaining > 0; c++) {

                    // Choose a class for this seat.
                    // Rule: the class cannot match the left or upper
                    // student. From the allowed classes, pick the one
                    // with the most students still waiting.
                    int best = -1;
                    size_t bestWaiting = 0;

                    for (size_t i = 0; i < d.queues.size(); i++) {
                        size_t waiting = d.queues[i].size() - d.next[i];
                        if (waiting == 0) continue;

                        const Student& candidate = d.queues[i][d.next[i]];
                        bool leftSame = c > 0 && rp.seats[r][c-1].occupied &&
                            sameClass(candidate, rp.seats[r][c-1].student);
                        bool upperSame = r > 0 && rp.seats[r-1][c].occupied &&
                            sameClass(candidate, rp.seats[r-1][c].student);
                        if (leftSame || upperSame) continue;

                        if (waiting > bestWaiting) {
                            bestWaiting = waiting;
                            best = (int)i;
                        }
                    }

                    if (best == -1) continue;   // no one fits, seat stays empty

                    rp.seats[r][c].occupied = true;
                    rp.seats[r][c].student = d.queues[best][d.next[best]++];
                    d.remaining--;
                }
            }
            plan.roomPlans.push_back(rp);
        }
    }

    // If rooms finished, some students may be left.
    // We report them honestly in the unassigned list.
    for (const DeptWork& d : work) {
        for (size_t i = 0; i < d.queues.size(); i++) {
            for (size_t j = d.next[i]; j < d.queues[i].size(); j++) {
                plan.unassigned.push_back(d.queues[i][j]);
            }
        }
    }
    return plan;
}

// ---------- Checking the plan ----------
// This function checks the finished plan again from the start.
// It returns a list of problems. Empty list means the plan is correct.

vector<string> validateSlotPlan(const SlotPlan& plan) {
    vector<string> problems;
    set<string> rollNumbers;

    for (const RoomPlan& rp : plan.roomPlans) {
        for (int r = 0; r < rp.room.rows; r++) {
            for (int c = 0; c < rp.room.cols; c++) {
                const Seat& seat = rp.seats[r][c];
                if (!seat.occupied) continue;

                if (seat.student.department != rp.department) {
                    problems.push_back(rp.room.id + ": " +
                        seat.student.rollNo + " is not from " + rp.department);
                }
                if (!rollNumbers.insert(seat.student.rollNo).second) {
                    problems.push_back(seat.student.rollNo +
                                       " is seated twice in this slot");
                }
                // Check right and below only. Every pair is checked once.
                if (c + 1 < rp.room.cols && rp.seats[r][c+1].occupied &&
                    sameClass(seat.student, rp.seats[r][c+1].student)) {
                    problems.push_back(rp.room.id + ": " +
                        seat.student.rollNo + " sits beside " +
                        rp.seats[r][c+1].student.rollNo + " (same class)");
                }
                if (r + 1 < rp.room.rows && rp.seats[r+1][c].occupied &&
                    sameClass(seat.student, rp.seats[r+1][c].student)) {
                    problems.push_back(rp.room.id + ": " +
                        seat.student.rollNo + " sits in front of " +
                        rp.seats[r+1][c].student.rollNo + " (same class)");
                }
            }
        }
    }
    return problems;
}

// ---------- Showing the plan on screen ----------

void printSlotPlan(const SlotPlan& plan, const vector<Student>& students) {
    int expected = 0;
    for (const ExamGroup& g : plan.slot.groups) {
        expected += (int)studentsOf(students, g).size();
    }

    cout << "=== Slot " << plan.slot.id << " (Day " << plan.slot.day
         << ", " << plan.slot.time << ") - " << expected
         << " students ===" << endl;

    for (const RoomPlan& rp : plan.roomPlans) {
        int seated = 0;
        for (const vector<Seat>& row : rp.seats)
            for (const Seat& s : row) if (s.occupied) seated++;

        cout << endl << "Room " << rp.room.id << " (" << rp.department
             << ") - " << seated << " seated, "
             << rp.room.seats() - seated << " seats empty" << endl;

        for (const vector<Seat>& row : rp.seats) {
            cout << "   ";
            for (const Seat& s : row) {
                cout << left << setw(10)
                     << (s.occupied ? s.student.rollNo : "-----");
            }
            cout << endl;
        }
    }

    cout << endl;
    if (plan.unassigned.empty()) {
        cout << "Unassigned: none" << endl;
    } else {
        cout << "Unassigned (" << plan.unassigned.size() << "):";
        for (const Student& s : plan.unassigned) cout << " " << s.rollNo;
        cout << endl;
    }

    vector<string> problems = validateSlotPlan(plan);
    if (problems.empty()) {
        cout << "Validation: OK - no same-class neighbours, no duplicate "
             << "roll numbers, one department per room" << endl;
    } else {
        cout << "Validation: " << problems.size() << " problem(s)" << endl;
        for (const string& p : problems) cout << "   " << p << endl;
    }
    cout << endl;
}

// ---------- Sequential, parallel and tasks ----------
// All three call the same makePlanForOneSlot().
// Only one thing changes: who runs the slots.

// Lab 02 applied here: sequential version.
// One thread seats all slots, one by one.
vector<SlotPlan> runSequential(const vector<Slot>& slots,
                               const vector<Student>& students,
                               const vector<Room>& rooms) {
    vector<SlotPlan> plans(slots.size());
    for (size_t i = 0; i < slots.size(); i++) {
        plans[i] = makePlanForOneSlot(slots[i], students, rooms);
    }
    return plans;
}

vector<SlotPlan> runParallel(const vector<Slot>& slots,
                             const vector<Student>& students,
                             const vector<Room>& rooms) {
    vector<SlotPlan> plans(slots.size());

    // Lab 01 applied here: parallel for makes a team of threads.
    // Lab 03 applied here: schedule(dynamic). A free thread takes
    // the next slot, so no thread sits idle.
    // Lab 04 applied here: default(none). har thread apna plan banay ga is liya lab 7 yani producer consumer ki zarurat nhi ha shared queue ha hi nhi Every variable is declared.
    // slots, students and rooms are only read. Each thread writes
    // only its own plans[i], so there is no race condition.
    // Lab 07 is NOT applied here: there is no shared queue and no
    // shared writing, so critical/atomic are not needed.

    // parallel runnnn
    #pragma omp parallel for schedule(dynamic) default(none) shared(slots, students, rooms, plans)
    for (int i = 0; i < (int)slots.size(); i++) {
        plans[i] = makePlanForOneSlot(slots[i], students, rooms);
    }
    return plans;
}

// Lab 05 applied here: tasks version.
// One thread makes one task for each slot. Free threads do the tasks.
vector<SlotPlan> runTasks(const vector<Slot>& slots,
                          const vector<Student>& students,
                          const vector<Room>& rooms) {
    vector<SlotPlan> plans(slots.size());

    #pragma omp parallel
    #pragma omp single
    {
        for (int i = 0; i < (int)slots.size(); i++) {
            // Lab 05 applied here: one task for each slot.
            #pragma omp task shared(plans, slots, students, rooms) firstprivate(i)
            plans[i] = makePlanForOneSlot(slots[i], students, rooms);
        }
        // Lab 05 applied here: wait for all tasks to finish.
        #pragma omp taskwait
    }
    return plans;
}

// Check that two answers are exactly the same, seat by seat.
// Parallel running must change only the time, not the answer.
bool samePlans(const vector<SlotPlan>& a, const vector<SlotPlan>& b) {
    if (a.size() != b.size()) return false;

    for (size_t i = 0; i < a.size(); i++) {
        if (a[i].roomPlans.size() != b[i].roomPlans.size()) return false;
        if (a[i].unassigned.size() != b[i].unassigned.size()) return false;

        for (size_t r = 0; r < a[i].roomPlans.size(); r++) {
            const RoomPlan& x = a[i].roomPlans[r];
            const RoomPlan& y = b[i].roomPlans[r];
            if (x.room.id != y.room.id || x.department != y.department)
                return false;

            for (int row = 0; row < x.room.rows; row++) {
                for (int col = 0; col < x.room.cols; col++) {
                    if (x.seats[row][col].occupied !=
                        y.seats[row][col].occupied) return false;
                    if (x.seats[row][col].occupied &&
                        x.seats[row][col].student.rollNo !=
                        y.seats[row][col].student.rollNo) return false;
                }
            }
        }
    }
    return true;
}

// ---------- Writing CSV reports ----------

void writeReports(const vector<SlotPlan>& plans, const string& folder) {
    std::filesystem::create_directories(folder);

    ofstream seating(folder + "/seating_plan.csv");
    seating << "slot_id,day,time,room_id,department,row,col,"
               "roll_no,semester,section\n";

    for (const SlotPlan& plan : plans) {
        for (const RoomPlan& rp : plan.roomPlans) {
            for (int r = 0; r < rp.room.rows; r++) {
                for (int c = 0; c < rp.room.cols; c++) {
                    const Seat& seat = rp.seats[r][c];
                    if (!seat.occupied) continue;
                    // Row and col start from 1 in the file.
                    seating << plan.slot.id << ',' << plan.slot.day << ','
                            << plan.slot.time << ',' << rp.room.id << ','
                            << rp.department << ',' << r + 1 << ',' << c + 1
                            << ',' << seat.student.rollNo << ','
                            << seat.student.semester << ','
                            << seat.student.section << '\n';
                }
            }
        }
    }

    ofstream unassigned(folder + "/unassigned.csv");
    unassigned << "slot_id,day,time,roll_no,department,semester,section\n";
    for (const SlotPlan& plan : plans) {
        for (const Student& s : plan.unassigned) {
            unassigned << plan.slot.id << ',' << plan.slot.day << ','
                       << plan.slot.time << ',' << s.rollNo << ','
                       << s.department << ',' << s.semester << ','
                       << s.section << '\n';
        }
    }
}

// ---------- Benchmark ----------  compare speed aik dafa run krny sy sae time nhi ata is liya 2 sy 3 dafa run krna prta ha
// Lab 02 applied here: sequential time vs parallel time,
// speedup and efficiency, measured with omp_get_wtime().
// Lab 08 also applies here: each test runs 3 times.

int runBenchmark(const vector<Student>& students,
                 const vector<Room>& rooms,
                 const vector<Slot>& slots) {
    const int repeats = 3;
    const int threads = omp_get_max_threads();

    cout << "Benchmark: " << slots.size() << " slots, seating only." << endl;
    cout << "File reading and CSV writing are not counted in the time."
         << endl;
    cout << "Best of " << repeats << " runs each, " << threads
         << " OpenMP threads available." << endl << endl;

    vector<SlotPlan> sequentialPlans, parallelPlans;
    double bestSequential = 1e100, bestParallel = 1e100;

    for (int i = 0; i < repeats; i++) {
        double start = omp_get_wtime();
        sequentialPlans = runSequential(slots, students, rooms);
        double elapsed = omp_get_wtime() - start;
        if (elapsed < bestSequential) bestSequential = elapsed;
        cout << "  sequential run " << i + 1 << ": " << fixed
             << setprecision(3) << elapsed << " s" << endl;
    }

    for (int i = 0; i < repeats; i++) {
        double start = omp_get_wtime();
        parallelPlans = runParallel(slots, students, rooms);
        double elapsed = omp_get_wtime() - start;
        if (elapsed < bestParallel) bestParallel = elapsed;
        cout << "  parallel   run " << i + 1 << ": " << fixed
             << setprecision(3) << elapsed << " s" << endl;
    }

    // On very small data both times can be 0. Dividing 0 by 0
    // would print "nan", so say clearly that it is too small.
    bool tooSmall = bestSequential < 0.001 || bestParallel < 0.001;
    double speedup = tooSmall ? 0 : bestSequential / bestParallel;
    cout << endl;
    cout << "Sequential : " << fixed << setprecision(3)
         << bestSequential << " s" << endl;
    cout << "Parallel   : " << bestParallel << " s  (" << threads
         << " threads)" << endl;
    if (tooSmall) {
        cout << "Speedup    : too small to measure on this data" << endl;
        cout << "Efficiency : too small to measure on this data" << endl << endl;
        cout << "Use the large data for timing: "
                "planner.exe random_large_data --benchmark" << endl << endl;
    } else {
        cout << "Speedup    : " << setprecision(2) << speedup << "x" << endl;
        cout << "Efficiency : " << setprecision(0)
             << speedup / threads * 100 << "%" << endl << endl;
    }

    // Lab 04 applied here: reduction.
    // Each thread counts its own part. OpenMP adds the parts at the end.
    long problems = 0, unassigned = 0, seated = 0;
    #pragma omp parallel for reduction(+:problems, unassigned, seated) default(none) shared(parallelPlans)
    for (int i = 0; i < (int)parallelPlans.size(); i++) {
        const SlotPlan& plan = parallelPlans[i];
        problems += (long)validateSlotPlan(plan).size();
        unassigned += (long)plan.unassigned.size();
        for (const RoomPlan& rp : plan.roomPlans)
            for (const vector<Seat>& row : rp.seats)
                for (const Seat& s : row) if (s.occupied) seated++;
    }

    bool identical = samePlans(sequentialPlans, parallelPlans);
    cout << "Correctness" << endl;
    cout << "  Parallel plan identical to sequential : "
         << (identical ? "YES" : "NO") << endl;
    cout << "  Rule violations across " << slots.size()
         << " slots          : " << problems << endl;
    cout << "  Students seated / unassigned          : " << seated
         << " / " << unassigned << endl;

    std::filesystem::create_directories("output");
    ofstream report("output/benchmark_results.csv");
    report << "slots,threads,sequential_seconds,parallel_seconds,"
              "speedup,efficiency_percent,identical,rule_violations,"
              "seated,unassigned\n";
    report << slots.size() << ',' << threads << ',' << fixed
           << setprecision(4) << bestSequential << ',' << bestParallel
           << ',' << setprecision(2) << speedup << ','
           << setprecision(0) << speedup / threads * 100 << ','
           << (identical ? "yes" : "no") << ',' << problems << ','
           << seated << ',' << unassigned << '\n';
    cout << endl << "Wrote output/benchmark_results.csv" << endl;

    return (identical && problems == 0) ? 0 : 1;
}

// ---------- Scaling ----------
// Lab 08 applied here: strong scaling.
// The data stays the same. Only the number of threads changes.
// Lab 06 also applies here: thread count is the changed parameter.

int runScaling(const vector<Student>& students,
               const vector<Room>& rooms,
               const vector<Slot>& slots) {
    const int repeats = 3;
    const int maximum = omp_get_max_threads();

    vector<int> threadCounts;
    for (int t : {1, 2, 4, 8, 16}) {
        if (t <= maximum) threadCounts.push_back(t);
    }
    if (threadCounts.empty() || threadCounts.back() != maximum) {
        threadCounts.push_back(maximum);
    }

    cout << "Thread scaling: " << slots.size()
         << " slots, seating only, best of " << repeats
         << " runs each." << endl;
    cout << "Speedup is measured against the sequential version."
         << endl << endl;

    // First, sequential time. All speedups use this as the base.
    vector<SlotPlan> sequentialPlans;
    double bestSequential = 1e100;
    for (int i = 0; i < repeats; i++) {
        double start = omp_get_wtime();
        sequentialPlans = runSequential(slots, students, rooms);
        double elapsed = omp_get_wtime() - start;
        if (elapsed < bestSequential) bestSequential = elapsed;
    }
    cout << "Sequential (no OpenMP): " << fixed << setprecision(3)
         << bestSequential << " s" << endl << endl;

    std::filesystem::create_directories("output");
    ofstream report("output/scaling_results.csv");
    report << "threads,seconds,speedup,efficiency_percent,identical\n";

    cout << left << setw(10) << "Threads" << setw(12) << "Time (s)"
         << setw(12) << "Speedup" << setw(14) << "Efficiency"
         << "Same answer?" << endl;

    bool allIdentical = true;
    for (int threads : threadCounts) {
        omp_set_num_threads(threads);

        vector<SlotPlan> plans;
        double best = 1e100;
        for (int i = 0; i < repeats; i++) {
            double start = omp_get_wtime();
            plans = runParallel(slots, students, rooms);
            double elapsed = omp_get_wtime() - start;
            if (elapsed < best) best = elapsed;
        }

        bool identical = samePlans(sequentialPlans, plans);
        allIdentical = allIdentical && identical;
        // Same guard as the benchmark: never divide by a 0 time.
        bool tooSmall = bestSequential < 0.001 || best < 0.001;
        double speedup = tooSmall ? 0 : bestSequential / best;

        cout << left << setw(10) << threads
             << setw(12) << fixed << setprecision(3) << best;
        if (tooSmall) {
            cout << setw(12) << "-"
                 << setw(14) << "-"
                 << (identical ? "YES" : "NO") << endl;
        } else {
            cout << setw(12) << setprecision(2) << speedup
                 << setw(14) << (to_string((int)(speedup / threads * 100 + 0.5)) + "%")
                 << (identical ? "YES" : "NO") << endl;
        }

        report << threads << ',' << fixed << setprecision(4) << best
               << ',' << setprecision(2) << speedup << ','
               << setprecision(0) << speedup / threads * 100 << ','
               << (identical ? "yes" : "no") << '\n';
    }

    omp_set_num_threads(maximum);
    cout << endl
         << "Four threads do not give four times the speed. Threads "
            "share memory and cache, and a laptop may have fewer "
            "physical cores than logical ones." << endl;
    cout << "Wrote output/scaling_results.csv" << endl;
    return allIdentical ? 0 : 1;
}

// ---------- Scheduling comparison ----------
// Lab 03 and Lab 06 applied here. Wohi data, wohi slots, sirf schedule badalta hai. Teeno ka time naapa jata hai aur jawab mila kar dekha jata hai.
// Same data, same slots. Only the schedule changes:
// static, dynamic, then guided.

int runSchedules(const vector<Student>& students,
                 const vector<Room>& rooms,
                 const vector<Slot>& slots) {
    const int repeats = 3;
    vector<SlotPlan> reference = runSequential(slots, students, rooms);

    cout << "Scheduling comparison: " << slots.size() << " slots, "
         << omp_get_max_threads() << " threads, best of " << repeats
         << " runs each." << endl << endl;
    cout << left << setw(12) << "Schedule" << setw(12) << "Time (s)"
         << "Same answer?" << endl;

    const char* names[3] = {"static", "dynamic", "guided"};
    bool allIdentical = true;

    for (int kind = 0; kind < 3; kind++) {
        vector<SlotPlan> plans(slots.size());
        double best = 1e100;

        for (int r = 0; r < repeats; r++) {
            double start = omp_get_wtime();

            if (kind == 0) {
                // Lab 03 applied here: static scheduling.
                #pragma omp parallel for schedule(static) default(none) shared(slots, students, rooms, plans)
                for (int i = 0; i < (int)slots.size(); i++)
                    plans[i] = makePlanForOneSlot(slots[i], students, rooms);
            } else if (kind == 1) {
                // Lab 03 applied here: dynamic scheduling.
                #pragma omp parallel for schedule(dynamic) default(none) shared(slots, students, rooms, plans)
                for (int i = 0; i < (int)slots.size(); i++)
                    plans[i] = makePlanForOneSlot(slots[i], students, rooms);
            } else {
                // Lab 03 applied here: guided scheduling.
                #pragma omp parallel for schedule(guided) default(none) shared(slots, students, rooms, plans)
                for (int i = 0; i < (int)slots.size(); i++)
                    plans[i] = makePlanForOneSlot(slots[i], students, rooms);
            }

            double elapsed = omp_get_wtime() - start;
            if (elapsed < best) best = elapsed;
        }

        bool identical = samePlans(reference, plans);
        allIdentical = allIdentical && identical;
        cout << left << setw(12) << names[kind]
             << setw(12) << fixed << setprecision(3) << best
             << (identical ? "YES" : "NO") << endl;
    }

    cout << endl << "The answer is the same with every schedule. "
            "Only the time changes." << endl;
    return allIdentical ? 0 : 1;
}

// ---------- Main ----------

// argc aur argv woh cheezein hain jo tum command mein likhte ho.
// Agar --benchmark likha hai to benchmark wala mode on ho jata hai.
// Agar koi folder ka naam likha hai, maslan random_large_data, to woh
// data folder ban jata hai. Kuch na likho to data folder use hota hai.
int main(int argc, char* argv[]) {
    string dataFolder = "data";
    bool benchmark = false;
    bool scaling = false;
    bool schedules = false;
    bool tasks = false;

    // Read the command given by the user.
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--benchmark") {
            benchmark = true;
        } else if (arg == "--scaling") {
            scaling = true;
        } else if (arg == "--schedules") {
            schedules = true;
        } else if (arg == "--tasks") {
            tasks = true;
        } else {
            dataFolder = arg;
        }
    }

    // Lab 05 applied here: sections.
    // The three files are separate, so read them at the same time.
    // Each section writes a different vector, so there is no conflict.
    vector<Student> students;
    vector<Room> rooms;
    vector<Slot> slots;
    #pragma omp parallel sections
    {
        #pragma omp section
        students = readStudents(dataFolder + "/students.csv");
        #pragma omp section
        rooms = readRooms(dataFolder + "/rooms.csv");
        #pragma omp section
        slots = readSlots(dataFolder + "/slots.csv");
    }

    cout << "Loaded " << students.size() << " students, "
         << rooms.size() << " rooms, "
         << slots.size() << " slots from " << dataFolder << "/"
         << endl;
    // Lab 01 applied here: show how many threads OpenMP can use.
    cout << "OpenMP threads available: " << omp_get_max_threads()
         << endl << endl;

    if (schedules) return runSchedules(students, rooms, slots);
    if (scaling) return runScaling(students, rooms, slots);
    if (benchmark) return runBenchmark(students, rooms, slots);

    // Normal run. With --tasks, slots are done by OpenMP tasks.
    // Lab 05 applied here: tasks version.
    vector<SlotPlan> plans = tasks ? runTasks(slots, students, rooms)
                                   : runParallel(slots, students, rooms);

    for (const SlotPlan& plan : plans) {
        printSlotPlan(plan, students);
    }

    writeReports(plans, "output");
    cout << "Wrote output/seating_plan.csv and output/unassigned.csv"
         << endl;
    return 0;
}
