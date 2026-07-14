#include <bits/stdc++.h>
using namespace std;

// =====================================================================
//  CPU SCHEDULING SIMULATOR
//  FCFS, SJF, SRTF, Priority (Non-Preemptive & Preemptive), Round Robin.
//
//  Generic core engines handle non-preemptive and preemptive execution
//  by accepting a behavioral comparator lambda.
// =====================================================================

struct Process {
    int pid, arrivalTime, burstTime, priority;
    int remainingTime, completionTime;

    Process(int id, int at, int bt, int pr = 0)
        : pid(id), arrivalTime(at), burstTime(bt), priority(pr),
          remainingTime(bt), completionTime(0) {}

    void reset() { remainingTime = burstTime; completionTime = 0; }
};

class Scheduler {
    vector<Process> processes;
    vector<tuple<int, int, int>> gantt;   // Stores {pid, start_time, end_time}. pid == -1 indicates IDLE
    int n;

    void resetAll() {
        for (auto& p : processes) p.reset();
        gantt.clear();
    }

    void addTick(int pid, int t) {
        if (!gantt.empty() && get<0>(gantt.back()) == pid) get<2>(gantt.back()) = t + 1;
        else gantt.push_back({pid, t, t + 1});
    }

    static int barWidth(int s, int e) { return max((e - s) * 2, 6); }

    // Renders the execution timeline visually
    void printGantt() {
        cout << "\n  Gantt Chart:\n  ";
        for (auto& t : gantt) cout << "+" << string(barWidth(get<1>(t), get<2>(t)), '-');
        cout << "+\n  ";
        for (auto& [pid, s, e] : gantt) {
            int w = barWidth(s, e);
            string lbl = pid == -1 ? "IDLE" : "P" + to_string(pid);
            int lp = (w - (int)lbl.size()) / 2;
            cout << "|" << string(lp, ' ') << lbl << string(w - lp - (int)lbl.size(), ' ');
        }
        cout << "|\n  ";
        for (auto& t : gantt) cout << "+" << string(barWidth(get<1>(t), get<2>(t)), '-');
        cout << "+\n  ";
        for (auto& t : gantt) {
            string s = to_string(get<1>(t));
            // Pad spaces to align timeline coordinates with Gantt block edges
            cout << s << string(barWidth(get<1>(t), get<2>(t)) + 1 - (int)s.size(), ' ');
        }
        cout << get<2>(gantt.back()) << "\n";
    }

    // Prints metric statistics table
    void printTable() {
        vector<Process> s = processes;
        sort(s.begin(), s.end(), [](auto& a, auto& b) { return a.pid < b.pid; });

        double totWT = 0, totTAT = 0;
        cout << "\n  " << string(58, '-') << "\n";
        cout << "  PID   Arrival  Burst  Finish  Turnaround  Waiting\n";
        cout << "  " << string(58, '-') << "\n";
        
        for (auto& p : s) {
            int tat = p.completionTime - p.arrivalTime;
            int wt  = tat - p.burstTime;
            totTAT += tat; totWT += wt;
            
            string pidStr = to_string(p.pid);
            string atStr  = to_string(p.arrivalTime);
            string btStr  = to_string(p.burstTime);
            string ctStr  = to_string(p.completionTime);
            string tatStr = to_string(tat);

            cout << "  P" << pidStr << string(6 - pidStr.length(), ' ')
                 << atStr  << string(9 - atStr.length(), ' ')
                 << btStr  << string(7 - btStr.length(), ' ')
                 << ctStr  << string(8 - ctStr.length(), ' ')
                 << tatStr << string(12 - tatStr.length(), ' ')
                 << wt     << "\n";
        }
        cout << "  " << string(58, '-') << "\n" << fixed << setprecision(2);
        cout << "  Avg Waiting Time = " << totWT / n
             << "   Avg Turnaround Time = " << totTAT / n << "\n";
    }

public:
    explicit Scheduler(vector<Process> procs) : processes(move(procs)), n((int)processes.size()) {}

    // Core execution engine for non-preemptive algorithms (FCFS, SJF, Priority-NP)
    template <typename Cmp>
    void runNonPreemptive(const string& title, Cmp better) {
        resetAll();
        cout << "\n===== " << title << " =====\n";
        
        // Track ordering based entirely on process arrival order
        vector<int> arrival_order(n);
        iota(arrival_order.begin(), arrival_order.end(), 0);
        sort(arrival_order.begin(), arrival_order.end(), [&](int i, int j) {
            return processes[i].arrivalTime < processes[j].arrivalTime;
        });

        // Min-heap tracking ready queue candidates ordered by algorithm metric, arrival time, and PID
        auto heap_cmp = [&](int i, int j) {
            if (better(processes[i], processes[j])) return true;
            if (better(processes[j], processes[i])) return false;
            if (processes[i].arrivalTime != processes[j].arrivalTime) {
                return processes[i].arrivalTime > processes[j].arrivalTime; 
            }
            return i > j;
        };
        priority_queue<int, vector<int>, decltype(heap_cmp)> ready_queue(heap_cmp);

        int time = 0, finished = 0, idx = 0;

        while (finished < n) {
            // Populate the ready queue with all newly arrived processes
            while (idx < n && processes[arrival_order[idx]].arrivalTime <= time) {
                ready_queue.push(arrival_order[idx]);
                idx++;
            }
            // Handle idle duration if no processes have arrived yet
            if (ready_queue.empty()) {
                int nxt = processes[arrival_order[idx]].arrivalTime;
                gantt.push_back({-1, time, nxt});
                time = nxt;
                continue;
            }
            // Dispatch the highest priority process from the ready queue
            int pick = ready_queue.top(); ready_queue.pop();
            Process& p = processes[pick];
            gantt.push_back({p.pid, time, time + p.burstTime});
            time += p.burstTime;
            p.completionTime = time;
            finished++;
        }
        printGantt();
        printTable();
    }

    // Core execution engine for preemptive algorithms (SRTF, Priority-P) using event-driven time tracking
    template <typename Cmp>
    void runPreemptive(const string& title, Cmp better) {
        resetAll();
        cout << "\n===== " << title << " =====\n";
        
        vector<int> arrival_order(n);
        iota(arrival_order.begin(), arrival_order.end(), 0);
        sort(arrival_order.begin(), arrival_order.end(), [&](int i, int j) {
            return processes[i].arrivalTime < processes[j].arrivalTime;
        });

        auto heap_cmp = [&](int i, int j) {
            if (better(processes[i], processes[j])) return true;
            if (better(processes[j], processes[i])) return false;
            if (processes[i].arrivalTime != processes[j].arrivalTime) {
                return processes[i].arrivalTime > processes[j].arrivalTime; 
            }
            return i > j;
        };
        priority_queue<int, vector<int>, decltype(heap_cmp)> ready_queue(heap_cmp);

        int time = processes[arrival_order[0]].arrivalTime;
        int finished = 0, current = -1, idx = 0;

        while (finished < n) {
            // Load ready queue with processes arriving at or before the current timestamp
            while (idx < n && processes[arrival_order[idx]].arrivalTime <= time) {
                ready_queue.push(arrival_order[idx]);
                idx++;
            }

            // Log timeline tracking when the CPU sits idle
            if (current == -1 && ready_queue.empty()) {
                int nxt = processes[arrival_order[idx]].arrivalTime;
                if (!gantt.empty() && get<0>(gantt.back()) == -1) get<2>(gantt.back()) = nxt;
                else gantt.push_back({-1, time, nxt});
                time = nxt;
                continue;
            }

            // Allocate CPU to the most optimal candidate available
            if (current == -1) {
                current = ready_queue.top(); ready_queue.pop();
            } else if (!ready_queue.empty()) {
                int top_idx = ready_queue.top();
                // Check if the ready queue contains a strictly superior candidate to trigger preemption
                if (better(processes[current], processes[top_idx])) {
                    ready_queue.pop();
                    ready_queue.push(current);
                    current = top_idx;
                }
            }

            // Advance system timeline to the next key event boundary (arrival or completion)
            int next_event_time = time + processes[current].remainingTime;
            if (idx < n) {
                next_event_time = min(next_event_time, processes[arrival_order[idx]].arrivalTime);
            }

            int duration = next_event_time - time;
            if (!gantt.empty() && get<0>(gantt.back()) == processes[current].pid) {
                get<2>(gantt.back()) = next_event_time;
            } else {
                gantt.push_back({processes[current].pid, time, next_event_time});
            }

            processes[current].remainingTime -= duration;
            time = next_event_time;

            if (processes[current].remainingTime == 0) {
                processes[current].completionTime = time;
                finished++;
                current = -1;
            }
        }
        printGantt();
        printTable();
    }

    void runFCFS() {
        runNonPreemptive("1. FCFS - First Come First Served", [](const Process& a, const Process& b) {
            return a.arrivalTime > b.arrivalTime;
        });
    }
    void runSJF() {
        runNonPreemptive("2. SJF - Shortest Job First (Non-Preemptive)", [](const Process& a, const Process& b) {
            return a.burstTime > b.burstTime;
        });
    }
    void runSRTF() {
        runPreemptive("3. SRTF - Shortest Remaining Time First (Preemptive)",
            [](const Process& a, const Process& b) {
                return a.remainingTime > b.remainingTime;
            });
    }
    void runPriorityNP() {
        runNonPreemptive("4. Priority Scheduling (Non-Preemptive)", [](const Process& a, const Process& b) {
            return a.priority > b.priority;
        });
    }
    void runPriorityP() {
        runPreemptive("5. Priority Scheduling (Preemptive)",
            [](const Process& a, const Process& b) {
                return a.priority > b.priority;
            });
    }

    // Round Robin implementation utilizes a standard FIFO queue layout
    void runRoundRobin(int quantum) {
        resetAll();
        cout << "\n===== 6. Round Robin (Quantum = " << quantum << ") =====\n";

        vector<int> order(n);
        iota(order.begin(), order.end(), 0);
        sort(order.begin(), order.end(), [&](int a, int b) {
            return processes[a].arrivalTime < processes[b].arrivalTime;
        });

        queue<int> ready;
        int time = 0, finished = 0, idx = 0;
        auto enqueueArrivals = [&]() {
            while (idx < n && processes[order[idx]].arrivalTime <= time) ready.push(order[idx++]);
        };
        enqueueArrivals();

        while (finished < n) {
            // Handle CPU idle duration until the next process arrives
            if (ready.empty()) {                    
                int nxt = processes[order[idx]].arrivalTime;
                gantt.push_back({-1, time, nxt});
                time = nxt;
                enqueueArrivals();
                continue;
            }
            int i = ready.front(); ready.pop();
            Process& p = processes[i];
            int run = min(quantum, p.remainingTime);
            gantt.push_back({p.pid, time, time + run});
            time += run;
            p.remainingTime -= run;
            enqueueArrivals();                      // Load new arrivals into queue first
            if (p.remainingTime == 0) { p.completionTime = time; finished++; }
            else ready.push(i);                      // Re-queue the active thread behind new arrivals
        }
        printGantt();
        printTable();
    }

    void displayComparison() {
        cout << "\n===== Algorithm Comparison =====\n";
        cout << "  Algorithm          Preemptive  Starvation  Best For\n";
        cout << "  FCFS                No          No          Batch systems\n";
        cout << "  SJF                 No          Yes         Minimizing avg waiting time\n";
        cout << "  SRTF                Yes         Yes         Optimal avg waiting time\n";
        cout << "  Priority (NP)       No          Yes         Static-priority tasks\n";
        cout << "  Priority (P)        Yes         Yes         Strict-priority tasks\n";
        cout << "  Round Robin         Yes         No          Time-sharing systems\n";
        cout << "\n  Notes: SRTF is provably optimal for avg waiting time. Round Robin is\n";
        cout << "  the only one of the six with zero starvation. Priority starvation is\n";
        cout << "  fixed in practice via aging. SJF/SRTF need burst time up front, which\n";
        cout << "  real OSes don't have -- they estimate it via exponential averaging.\n";
    }
};

int main() {
    cout << "=== CPU Scheduling Simulator ===\n";
    int n;
    cout << "Number of processes: ";
    if (!(cin >> n)) return 0;

    vector<Process> processes;
    cout << "Priority: lower number = higher priority (used only by Priority algorithms)\n";
    for (int i = 1; i <= n; i++) {
        int at, bt, pr;
        cout << "P" << i << " Arrival Time : "; cin >> at;
        cout << "P" << i << " Burst Time   : "; cin >> bt;
        cout << "P" << i << " Priority     : "; cin >> pr;
        processes.push_back(Process(i, at, bt, pr));
    }
    int quantum;
    cout << "Time quantum for Round Robin: ";
    cin >> quantum;

    Scheduler scheduler(processes);
    int choice;
    do {
        cout << "\n1.FCFS  2.SJF  3.SRTF  4.PriorityNP  5.PriorityP  6.RoundRobin  7.RunAll  8.Comparison  0.Exit\n";
        cout << "Choice: ";
        if (!(cin >> choice)) break;
        switch (choice) {
            case 1: scheduler.runFCFS();       break;
            case 2: scheduler.runSJF();        break;
            case 3: scheduler.runSRTF();       break;
            case 4: scheduler.runPriorityNP(); break;
            case 5: scheduler.runPriorityP();  break;
            case 6: scheduler.runRoundRobin(quantum); break;
            case 7:
                scheduler.runFCFS(); scheduler.runSJF(); scheduler.runSRTF();
                scheduler.runPriorityNP(); scheduler.runPriorityP(); scheduler.runRoundRobin(quantum);
                scheduler.displayComparison();
                break;
            case 8: scheduler.displayComparison(); break;
            case 0: cout << "\nGoodbye!\n"; break;
            default: cout << "Invalid choice.\n";
        }
    } while (choice != 0);
}
/*
    Sample test case:
        4
        0 3 2
        1 5 1
        1 2 3
        12 4 4
        2
*/