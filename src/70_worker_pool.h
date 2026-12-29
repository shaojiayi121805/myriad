// ============================================================
// src/70_worker_pool.h - parallel divide-and-conquer thread pool WorkerPool / parallelFor
// ============================================================
// ------------------------------------------------------------
//  Parallel divide-and-conquer thread pool (task fn(tid, nt))
// ------------------------------------------------------------
inline bool &inPoolFlag() { static GjTlsSlot<bool> slot; return slot.get(); }

class WorkerPool {
public:
    std::vector<std::thread> ws;
    std::mutex mu;
    std::mutex runMu;
    std::condition_variable cvStart, cvDone;
    const std::function<void(int, int)> *job;
    int nt;
    int pending;
    uint64_t gen;
    bool stop;

    WorkerPool() : job(nullptr), nt(1), pending(0), gen(0), stop(false) {
        int n = gjThreadTarget();
        int cap = ::myriad::tuning::maxThreads();
        if (n > cap) n = cap;
                // one thread handles one task, avoiding creating all
        for (int t = 1; t < n; t++) ws.emplace_back([this, t]() { workerLoop(t); });
    }
    ~WorkerPool() {
        {
            std::lock_guard<std::mutex> lk(mu);
            stop = true;
            gen++;
        }
        cvStart.notify_all();
        for (size_t i = 0; i < ws.size(); i++) ws[i].join();
    }
    void workerLoop(int tid) {
        inPoolFlag() = true;
        uint64_t seen = 0;
        for (;;) {
            const std::function<void(int, int)> *jb = nullptr;
            int n = 1;
            {
                std::unique_lock<std::mutex> lk(mu);
                cvStart.wait(lk, [&]() { return stop || gen != seen; });
                if (stop) return;
                seen = gen;
                jb = job;
                n = nt;
            }
            bool active = (jb && tid < n);
            if (active) (*jb)(tid, n);
            if (active) {
                std::lock_guard<std::mutex> lk(mu);
                if (--pending == 0) cvDone.notify_all();
            }
        }
    }
    void run(int total, const std::function<void(int, int)> &f) {
        if (total <= 1 || inPoolFlag() || ws.empty()) { f(0, 1); return; }
        std::lock_guard<std::mutex> runLk(runMu);
        // The calling thread executes shard 0 too. Mark it in-pool as well so a
        // nested parallelFor() inside f() runs inline instead of re-locking runMu
        // (workerLoop() already marks worker threads in-pool).
        struct PoolFlagGuard {
            bool prev;
            explicit PoolFlagGuard(bool p) : prev(p) { inPoolFlag() = true; }
            ~PoolFlagGuard() { inPoolFlag() = prev; }
        } flagGuard(inPoolFlag());
        int maxw = (int)ws.size() + 1;
        int waves = (total + maxw - 1) / maxw;
                int n = (total + waves - 1) / waves; // spread tasks per wave to avoid excessive contention
        if (n > maxw) n = maxw;
        if (n < 1) n = 1;
        {
            std::lock_guard<std::mutex> lk(mu);
            job = &f;
            nt = n;
            pending = n - 1;
            gen++;
        }
        cvStart.notify_all();
        f(0, n);
        {
            std::unique_lock<std::mutex> lk(mu);
            cvDone.wait(lk, [&]() { return pending == 0; });
            job = nullptr;
        }
    }
};

inline WorkerPool &pool() {
    static WorkerPool p;
    return p;
}
inline void parallelFor(int total, const std::function<void(int, int)> &f) {
    pool().run(total, f);
}
