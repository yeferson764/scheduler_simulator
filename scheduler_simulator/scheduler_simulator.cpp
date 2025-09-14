// Simulador de planificador de CPU (Round-Robin y Priority preemptive)
// Ejemplos:
//   scheduler_simulator.exe rr 3
//   scheduler_simulator.exe prio

#include <iostream>
#include <vector>
#include <queue>
#include <algorithm>
#include <string>
#include <iomanip>

// ==== Colores ANSI ====
#define RESET   "\033[0m"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define YELLOW  "\033[33m"
#define BLUE    "\033[34m"
#define CYAN    "\033[36m"
#define MAGENTA "\033[35m"
#define BOLD    "\033[1m"

enum ProcessState { NEW, READY, RUNNING, BLOCKED, TERMINATED };

struct Process {
    int pid;
    int arrival;
    int priority;
    int dataSize;
    int totalCpu;
    int remaining;
    int ioStart;
    int ioDuration;
    int ioRemaining;
    ProcessState state;
    int cpuExecuted;
    int startTime;
    int finishTime;
    int waitingTime;

    Process(int pid_, int arrival_, int priority_, int dataSize_, int totalCpu_,
        int ioStart_, int ioDuration_)
        : pid(pid_), arrival(arrival_), priority(priority_), dataSize(dataSize_),
        totalCpu(totalCpu_), remaining(totalCpu_), ioStart(ioStart_), ioDuration(ioDuration_),
        ioRemaining(0), state(NEW), cpuExecuted(0), startTime(-1), finishTime(-1), waitingTime(0) {
    }

    std::string stateStr() const {
        switch (state) {
        case NEW: return BLUE "NEW" RESET;
        case READY: return CYAN "READY" RESET;
        case RUNNING: return GREEN "RUN" RESET;
        case BLOCKED: return YELLOW "BLOCK" RESET;
        case TERMINATED: return MAGENTA "TERM" RESET;
        }
        return "";
    }

    std::string toString() const {
        char buf[200];
        std::snprintf(buf, sizeof(buf), "P%d(rem=%d,st=%s)", pid, remaining, stateStr().c_str());
        return std::string(buf);
    }
};

// ==== Interfaz Scheduler ====
struct Scheduler {
    virtual ~Scheduler() {}
    virtual void addProcess(Process* p, int currentTime) = 0;
    virtual void onProcessBlocked(Process* p) = 0;
    virtual void onProcessFinished(Process* p) = 0;
    virtual void onNewArrival(Process* p, int currentTime) = 0;
    virtual Process* scheduleNext(int currentTime) = 0;
    virtual Process* getRunning() = 0;
    virtual std::string getName() = 0;
};

// ==== Round-Robin ====
struct RoundRobinScheduler : public Scheduler {
    std::queue<Process*> ready;
    int quantum;
    Process* running;
    int quantumUsed;

    RoundRobinScheduler(int q) : quantum(q > 0 ? q : 1), running(nullptr), quantumUsed(0) {}

    void addProcess(Process* p, int) override { p->state = READY; ready.push(p); }
    void onProcessBlocked(Process*) override { running = nullptr; quantumUsed = 0; }
    void onProcessFinished(Process*) override { running = nullptr; quantumUsed = 0; }
    void onNewArrival(Process* p, int t) override { addProcess(p, t); }
    Process* scheduleNext(int t) override {
        if (!running && !ready.empty()) {
            running = ready.front(); ready.pop();
            running->state = RUNNING;
            if (running->startTime == -1) running->startTime = t;
            quantumUsed = 0;
        }
        return running;
    }
    void afterTickUpdate(int) {
        if (running) {
            quantumUsed++;
            if (quantumUsed >= quantum && running->remaining > 0 && running->state == RUNNING) {
                running->state = READY;
                ready.push(running);
                running = nullptr;
                quantumUsed = 0;
            }
        }
    }
    Process* getRunning() override { return running; }
    std::string getName() override { return "Round-Robin (q=" + std::to_string(quantum) + ")"; }
};

// ==== Priority (preemptive) ====
struct PriorityScheduler : public Scheduler {
    struct Cmp {
        bool operator()(Process* a, Process* b) const {
            if (a->priority != b->priority) return a->priority > b->priority;
            return a->arrival > b->arrival;
        }
    };
    std::priority_queue<Process*, std::vector<Process*>, Cmp> ready;
    Process* running;

    PriorityScheduler() : running(nullptr) {}

    void addProcess(Process* p, int) override { p->state = READY; ready.push(p); }
    void onProcessBlocked(Process*) override { running = nullptr; }
    void onProcessFinished(Process*) override { running = nullptr; }
    void onNewArrival(Process* p, int) override {
        addProcess(p, 0);
        if (running && p->priority < running->priority) {
            running->state = READY;
            ready.push(running);
            running = nullptr;
        }
    }
    Process* scheduleNext(int t) override {
        if (!running && !ready.empty()) {
            running = ready.top(); ready.pop();
            running->state = RUNNING;
            if (running->startTime == -1) running->startTime = t;
        }
        return running;
    }
    Process* getRunning() override { return running; }
    std::string getName() override { return "Priority (preemptive)"; }
};

// ==== Simulador ====
struct Simulator {
    std::vector<Process> procsStorage;
    std::vector<Process*> procs;
    Scheduler* scheduler;
    int maxTicks;
    bool verbose;

    Simulator(const std::vector<Process>& inputProcs, Scheduler* sched, int maxT = 1000, bool v = true)
        : procsStorage(inputProcs), scheduler(sched), maxTicks(maxT), verbose(v) {
        for (auto& p : procsStorage) procs.push_back(&p);
    }

    void run() {
        int t = 0;
        std::vector<Process*> blocked;

        std::cout << BOLD "================= SIMULADOR DE PLANIFICACION =================\n" RESET;
        std::cout << "Algoritmo: " << scheduler->getName() << "\n\n";
        std::cout << "Procesos iniciales:\n";
        for (auto p : procs)
            std::cout << "  P" << p->pid << " | llegada=" << p->arrival
            << " | prioridad=" << p->priority
            << " | CPU=" << p->totalCpu
            << " | estado=" << p->stateStr() << "\n";
        std::cout << "-------------------------------------------------------------\n";

        while (t < maxTicks) {
            // llegadas
            for (auto p : procs) {
                if (p->arrival == t && p->state == NEW) {
                    std::cout << "[t=" << t << "] " << YELLOW "Llega" RESET << " P" << p->pid << "\n";
                    scheduler->onNewArrival(p, t);
                }
            }

            // planificar
            Process* running = scheduler->scheduleNext(t);

            // ejecutar
            if (running) {
                running->remaining--;
                running->cpuExecuted++;
                if (running->startTime == -1) running->startTime = t;

                std::cout << "[t=" << t << "] CPU: Ejecutando " << GREEN "P" RESET << running->pid
                    << " (rem=" << running->remaining << ")\n";

                if (running->ioStart >= 0 && running->cpuExecuted == running->ioStart && running->remaining > 0) {
                    running->state = BLOCKED;
                    running->ioRemaining = running->ioDuration;
                    blocked.push_back(running);
                    scheduler->onProcessBlocked(running);
                    std::cout << "    " << CYAN "P" RESET << running->pid
                        << " se " << YELLOW "BLOQUEA" RESET << " por I/O (dur=" << running->ioDuration << ")\n";
                }
                else if (running->remaining == 0) {
                    running->state = TERMINATED;
                    running->finishTime = t + 1;
                    scheduler->onProcessFinished(running);
                    std::cout << "    " << MAGENTA "P" RESET << running->pid
                        << " TERMINA (fin=" << running->finishTime << ")\n";
                }
                else {
                    if (auto rr = dynamic_cast<RoundRobinScheduler*>(scheduler))
                        rr->afterTickUpdate(t);
                }
            }
            else {
                std::cout << "[t=" << t << "] CPU: " << RED "IDLE" RESET << "\n";
            }

            // procesos bloqueados
            for (auto it = blocked.begin(); it != blocked.end();) {
                Process* bp = *it;
                bp->ioRemaining--;
                if (bp->ioRemaining <= 0) {
                    bp->state = READY;
                    bp->ioRemaining = 0;
                    scheduler->addProcess(bp, t);
                    std::cout << "    " << CYAN "P" RESET << bp->pid << " vuelve a READY\n";
                    it = blocked.erase(it);
                }
                else ++it;
            }

            // acumular tiempos de espera
            for (auto p : procs) if (p->state == READY) p->waitingTime++;

            // estados
            std::cout << "    Estados: ";
            for (auto p : procs) std::cout << p->toString() << "  ";
            std::cout << "\n";

            bool allDone = true;
            for (auto p : procs) if (p->state != TERMINATED) { allDone = false; break; }
            if (allDone) { std::cout << "[t=" << t << "] " << GREEN "Todos TERMINARON.\n" RESET; break; }

            t++;
        }

        // métricas
        std::cout << "\n" BOLD "=== MÉTRICAS ===" RESET "\n";
        std::cout << "Proceso | Llegada | Inicio | Fin  | Turnaround | Espera | Respuesta\n";
        std::cout << "-------------------------------------------------------------------\n";

        double sumTurn = 0, sumWait = 0, sumResp = 0;
        for (auto p : procs) {
            int turnaround = p->finishTime - p->arrival;
            int response = p->startTime - p->arrival;
            sumTurn += turnaround;
            sumWait += p->waitingTime;
            sumResp += response;

            std::cout << "P" << p->pid
                << std::setw(9) << p->arrival
                << std::setw(9) << p->startTime
                << std::setw(7) << p->finishTime
                << std::setw(12) << turnaround
                << std::setw(8) << p->waitingTime
                << std::setw(10) << response << "\n";
        }
        int n = (int)procs.size();
        std::cout << "-------------------------------------------------------------------\n";
        std::cout << "Promedios: Turnaround=" << (sumTurn / n)
            << " | Espera=" << (sumWait / n)
            << " | Respuesta=" << (sumResp / n) << "\n";
    }
};

// Procesos de ejemplo
std::vector<Process> createSampleProcesses() {
    std::vector<Process> v;
    v.emplace_back(1, 0, 2, 500, 10, 4, 3);
    v.emplace_back(2, 2, 1, 100, 6, -1, 0);
    v.emplace_back(3, 4, 3, 800, 8, 3, 2);
    return v;
}

int main(int argc, char* argv[]) {
    std::string mode = "rr";
    int quantum = 3;
    if (argc >= 2) mode = argv[1];
    if (argc >= 3) quantum = std::max(1, std::atoi(argv[2]));

    Scheduler* sched = nullptr;
    if (mode == "rr" || mode == "RR") sched = new RoundRobinScheduler(quantum);
    else if (mode == "prio" || mode == "priority") sched = new PriorityScheduler();
    else { std::cout << "Uso: SchedulerSimulator.exe [rr <quantum>] | [prio]\n"; return 0; }

    auto procs = createSampleProcesses();
    Simulator sim(procs, sched, 1000, true);
    sim.run();

    delete sched;
    std::cout << "\nPulse ENTER para salir...";
    std::cin.get();
    return 0;
}
