// ============================================================
// src/45_decimal_io.h - divide-and-conquer decimal output toDec (gjdec)
// ============================================================
// ------------------------------------------------------------
//  toDec: divide-and-conquer decimal conversion (base 10^18 chunks, recursive expansion)
//    P[k] = (10^18)^(2^k), static cache; x = q*P[k-1] + r recursively expanded
//    Small sizes call divmodSmall directly.
// ------------------------------------------------------------
namespace gjdec {
const u64 DECCH = 10000000000000000000ULL;

struct PowCache {
    std::mutex mu;
        std::deque<BigInt> v;                 // deque: push_back does not invalidate references to stored elements
    PowCache() { v.push_back(BigInt(DECCH)); }
};
inline const BigInt &pow18(int k) {
    static PowCache c;
    std::lock_guard<std::mutex> lk(c.mu);
    while ((int)c.v.size() <= k) {
        const BigInt &last = c.v.back();
        c.v.push_back(mulAbs(last, last));
    }
    return c.v[k];
}
// Precomputed powers of 10^19 base table (for block construction)
struct PowChunkCache {
    std::mutex mu;
    std::deque<std::pair<size_t, BigInt> > v;
};
inline const BigInt &powChunks(size_t n) {
    static PowChunkCache c;
    std::lock_guard<std::mutex> lk(c.mu);
    for (size_t i = 0; i < c.v.size(); i++) if (c.v[i].first == n) return c.v[i].second;
    BigInt r(1);
    int first = 1;
    for (size_t b = 0; (n >> b) != 0; b++) {
        if ((n >> b) & 1ULL) {
            if (first) { r = pow18((int)b); first = 0; }
            else r = mulAbs(r, pow18((int)b));
        }
    }
    if (c.v.size() < 256) {
        c.v.push_back(std::make_pair(n, BigInt()));
        c.v.back().second = r;
        return c.v.back().second;
    }
    static GjTlsSlot<BigInt> tmpSlot;
    BigInt &tmp = tmpSlot.get();
    tmp = r;
    return tmp;
}
inline void decRunPair(const std::function<void(int)> &f);
// Recursive cache: ch has 2^k 19-digit chunks (high chunk first, lowest chunk index 0)
inline BigInt parseRecArr(const u64 *ch, int k, bool allowPar) {
    if (k <= ::myriad::tuning::parseLeaf()) {
        BigInt r;
        size_t n = (size_t)1 << k;
        for (size_t i = n; i-- > 0;) {
            r.mulSmallInPlace(DECCH);
            r.addSmallInPlace(ch[i]);
        }
        return r;
    }
    size_t half = (size_t)1 << (k - 1);
    bool usePar = false;
    if (allowPar && k >= ::myriad::tuning::parseParMinK()) {
        size_t ext = 0;
        for (size_t i = (half << 1); i-- > half;) {
            if (ch[i]) { ext = i - half + 1; break; }
        }
        if (ext >= (half >> 1)) usePar = true;
    }
    BigInt lo, hi;
    if (usePar) {
        decRunPair([&](int tid) {
            if (tid == 0) lo = parseRecArr(ch, k - 1, false);
            else hi = parseRecArr(ch + half, k - 1, false);
        });
    } else {
        lo = parseRecArr(ch, k - 1, allowPar);
        hi = parseRecArr(ch + half, k - 1, allowPar);
    }
    if (hi.isZero()) return lo;
    hi = mulAbs(hi, pow18(k - 1));
    hi.addAbsInPlace(lo);
    return hi;
}
// At most one persistent worker thread plus one helper thread to avoid create/destroy overhead
inline uint64_t decPickWorkerMask() {
#if defined(_WIN32) && defined(_WIN32_WINNT) && (_WIN32_WINNT >= 0x0601)
    DWORD cur = GetCurrentProcessorNumber();
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if (len) {
        std::vector<char> buf(len);
        if (GetLogicalProcessorInformationEx(RelationProcessorCore,
                (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf.data(), &len)) {
            char *p = buf.data(), *end = p + len;
            int bestEff = -1;
            uint64_t bestMask = 0;
            uint64_t curBit = (cur < 64) ? (1ULL << cur) : 0;
            while (p < end) {
                auto *e = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)p;
                if (e->Relationship == RelationProcessorCore) {
                    uint64_t m = 0;
                    if (e->Processor.GroupMask[0].Group == 0)
                        m = (uint64_t)e->Processor.GroupMask[0].Mask;
                    if (m && (curBit == 0 || (m & curBit) == 0)) {
                        int eff = (int)e->Processor.EfficiencyClass;
                        if (eff > bestEff) { bestEff = eff; bestMask = m; }
                    }
                }
                if (e->Size == 0) break;
                p += e->Size;
            }
            if (bestMask) return bestMask;
        }
    }
#elif defined(_WIN32) && defined(_WIN32_WINNT) && (_WIN32_WINNT >= 0x0501)
        // _WIN32_WINNT < 0x0601: no Ex API and no EfficiencyClass;
        // fall back to legacy GetLogicalProcessorInformation, pick a core mask not containing current CPU.
    DWORD cur = GetCurrentProcessorNumber();
    DWORD len = 0;
    GetLogicalProcessorInformation(nullptr, &len);
    if (len) {
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> buf(
            len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION) + 1);
        if (GetLogicalProcessorInformation(buf.data(), &len)) {
            size_t n = len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION);
            uint64_t curBit = (cur < 64) ? (1ULL << cur) : 0;
            for (size_t i = 0; i < n; i++) {
                if (buf[i].Relationship != RelationProcessorCore) continue;
                uint64_t m = (uint64_t)buf[i].ProcessorMask;
                if (m && (curBit == 0 || (m & curBit) == 0)) return m;
            }
        }
    }
#endif
    return 0;
}
class DecPairWorker {
public:
    struct Impl {
        std::mutex mu;
        std::condition_variable cvStart, cvDone;
        std::mutex waitMu;
        const std::function<void(int)> *job;
        std::atomic<uint64_t> gen;
        std::atomic<bool> done, stop;
        Impl() : job(nullptr), gen(0), done(true), stop(false) {}
        void loop() {
            uint64_t seen = 0;
            for (;;) {
                if (stop.load(std::memory_order_acquire)) return;
                uint64_t curGen = gen.load(std::memory_order_acquire);
                if (curGen == seen) {
                    std::unique_lock<std::mutex> lk(mu);
                    cvStart.wait(lk, [&]() {
                        return stop.load(std::memory_order_acquire) ||
                               gen.load(std::memory_order_acquire) != seen;
                    });
                    if (stop.load(std::memory_order_acquire)) return;
                    curGen = gen.load(std::memory_order_acquire);
                }
                seen = curGen;
                const std::function<void(int)> *jb = job;
                (*jb)(1);
                {
                    std::lock_guard<std::mutex> lk(waitMu);
                    done.store(true, std::memory_order_release);
                }
                cvDone.notify_all();
                for (int sp = 0; sp < 20000; sp++) {
                    if (stop.load(std::memory_order_relaxed) ||
                        gen.load(std::memory_order_acquire) != seen) break;
                    gjCpuPause();
                }
            }
        }
        void run(const std::function<void(int)> &f) {
            {
                std::lock_guard<std::mutex> lk(mu);
                job = &f;
                {
                    std::lock_guard<std::mutex> lk2(waitMu);
                    done.store(false, std::memory_order_release);
                }
                gen.fetch_add(1, std::memory_order_release);
            }
            cvStart.notify_one();
            f(0);
            for (int sp = 0; sp < 200000; sp++) {
                if (done.load(std::memory_order_acquire)) { job = nullptr; return; }
                gjCpuPause();
            }
            {
                std::unique_lock<std::mutex> lk(waitMu);
                cvDone.wait(lk, [&]() { return done.load(std::memory_order_acquire); });
            }
            job = nullptr;
        }
    };
    std::shared_ptr<Impl> impl;
    std::thread th;
    DecPairWorker() : impl(std::make_shared<Impl>()) {
        std::shared_ptr<Impl> sp = impl;
        th = std::thread([sp]() {
#ifdef _WIN32
#if defined(MYRIAD_DEC_WORKER_PIN) && MYRIAD_DEC_WORKER_PIN
            uint64_t targetMask = decPickWorkerMask();
            if (targetMask) {
                uint64_t bit = targetMask & (~targetMask + 1);
                gjPinCurrentThread((GjCpuMask)bit);
            }
#endif
#endif
            sp->loop();
        });
        // Detach immediately, while the helper is guaranteed alive waiting for
        // its first job.  Detaching from ~DecPairWorker races with the helper's
        // own exit (winpthreads can return ESRCH once it has terminated), and
        // joining there deadlocks because thread_local teardown runs under the
        // Windows loader lock while the helper's exit also needs that lock.
        th.detach();
    }
    ~DecPairWorker() {
        impl->stop.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(impl->mu);
            impl->gen.fetch_add(1, std::memory_order_release);
        }
        impl->cvStart.notify_all();
    }
    void run(const std::function<void(int)> &f) { impl->run(f); }
};
inline void decRunPair(const std::function<void(int)> &f) {
    static GjTlsSlot<DecPairWorker> slot;
    slot.get().run(f);
}
inline void rec(const BigInt &x, size_t chunks, GjVec &out, bool allowPar = false) {
    if (x.d.empty()) {
        out.insert(out.end(), chunks, 0);
        return;
    }
    if (chunks <= ::myriad::tuning::decRecMinChunks() || x.d.size() <= ::myriad::tuning::decLeaf()) {
        GjVec cur(x.d.begin(), x.d.end());
        size_t got = 0;
        while (got < chunks && !cur.empty()) {
            u64 r = 0;
            for (size_t i = cur.size(); i-- > 0;)
                cur[i] = div128by64(r, cur[i], DECCH, r);
            while (!cur.empty() && cur.back() == 0) cur.pop_back();
            out.push_back(r);
            got++;
        }
        out.insert(out.end(), chunks - got, 0);
        return;
    }
    size_t lowN = chunks >> 1;
    size_t highN = chunks - lowN;
    const BigInt &pw = powChunks(lowN);
    if (cmpAbs(x, pw) < 0) {
        rec(x, lowN, out, allowPar);
        out.insert(out.end(), highN, 0);
        return;
    }
    BigInt q, r;
    divmodAbs(x, pw, q, r);
    if (allowPar && r.d.size() >= ::myriad::tuning::decParMin() && q.d.size() >= ::myriad::tuning::decParMin() &&
        r.d.size() <= 2 * q.d.size() && q.d.size() <= 2 * r.d.size()) {
        GjVec oR, oQ;
        oR.reserve(lowN); oQ.reserve(highN);
        decRunPair([&](int tid) {
            if (tid == 0) rec(r, lowN, oR, false);
            else rec(q, highN, oQ, false);
        });
        out.insert(out.end(), oR.begin(), oR.end());
        out.insert(out.end(), oQ.begin(), oQ.end());
        return;
    }
    rec(r, lowN, out, allowPar);
    rec(q, highN, out, allowPar);
}
} // namespace gjdec

inline std::string BigInt::toDec() const {
    if (d.empty()) return "0";
    GjVec parts;
    size_t bits = bitLength();
    if (bits <= 512) {
        parts.reserve((bits * 30103ULL) / 100000ULL / 19 + 1);
        GjVec cur(d.begin(), d.end());
        while (!cur.empty()) {
            u64 rem = 0;
            for (size_t i = cur.size(); i-- > 0;)
                cur[i] = div128by64(rem, cur[i], gjdec::DECCH, rem);
            while (!cur.empty() && cur.back() == 0) cur.pop_back();
            parts.push_back(rem);
        }
        if (parts.empty()) parts.push_back(0);
    } else {
                size_t digits = (bits * 30103ULL) / 100000ULL + 1;   // upper bound on decimal digit count
        size_t chunks = (digits + 18) / 19;
        parts.reserve(chunks);
        BigInt mag; mag.d = d; mag.neg = false;
        gjdec::rec(mag, chunks, parts, true);
        while (parts.size() > 1 && parts.back() == 0) parts.pop_back();
        if (parts.empty()) parts.push_back(0);
    }
    static const std::string dig2 = []() {
        std::string t; t.resize(200);
        for (int i = 0; i < 100; i++) { t[2 * i] = (char)('0' + i / 10); t[2 * i + 1] = (char)('0' + i % 10); }
        return t;
    }();
    u64 top = parts.back();
    size_t topDigits = 1;
    for (u64 t = top; t >= 10; t /= 10) topDigits++;
    size_t total = (neg ? 1 : 0) + topDigits + 19 * (parts.size() - 1);
    std::string out;
    out.resize(total);
    size_t pos = total;
    for (size_t i = 0; i + 1 < parts.size(); i++) {
        u64 v = parts[i];
        for (int j = 0; j < 9; j++) {
            u64 q = v / 100; unsigned r = (unsigned)(v - q * 100);
            out[--pos] = dig2[r * 2 + 1]; out[--pos] = dig2[r * 2];
            v = q;
        }
        out[--pos] = (char)('0' + (int)v);
    }
    size_t done = 0;
    while (done + 1 < topDigits) {
        u64 q = top / 100; unsigned r = (unsigned)(top - q * 100);
        out[--pos] = dig2[r * 2 + 1]; out[--pos] = dig2[r * 2];
        top = q; done += 2;
    }
    if (done < topDigits) out[--pos] = (char)('0' + (int)top);
    if (neg) out[0] = '-';
    return out;
}
