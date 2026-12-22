// The tools agents call: find (names anywhere), grep (text under a folder) and recent (what the user has been working
// on). The answers are plain text, short, and say why each result is there, so an agent can decide without opening
// every file. Every call goes to the log.

struct ToolOut {
    std::wstring text;
    bool error = false;
    bool nothing = false;  // it found nothing
    bool cut = false;      // the time budget ended it: the answer is part of what there is
    std::wstring code;     // an error's kind, for programs (PROTOCOL.md): bad_args, not_found... ("failed" when empty)
};

std::wstring ArgStr(const Json& a, const char* k) {
    const Json* v = a.at(k);
    if (!v) return L"";
    if (v->kind == Json::Str) return Wide(v->s);
    if (v->kind == Json::Num) return std::to_wstring(static_cast<long long>(v->n));
    return L"";
}
int ArgInt(const Json& a, const char* k, int def, int lo, int hi) {
    const Json* v = a.at(k);
    int x = def;
    if (v && v->kind == Json::Num) x = static_cast<int>(v->n);
    else if (v && v->kind == Json::Str && !v->s.empty()) x = atoi(v->s.c_str());
    return std::clamp(x, lo, hi);
}
bool ArgBool(const Json& a, const char* k, bool def) {
    const Json* v = a.at(k);
    if (!v) return def;
    if (v->kind == Json::Bool) return v->b;
    if (v->kind == Json::Str) return v->s == "true" || v->s == "yes" || v->s == "1";
    if (v->kind == Json::Num) return v->n != 0;
    return def;
}
// A list given as an array or as one string separated by commas or spaces.
std::vector<std::wstring> ArgList(const Json& a, const char* k) {
    std::vector<std::wstring> out;
    const Json* v = a.at(k);
    if (!v) return out;
    auto split = [&](const std::wstring& s) {
        std::wstring cur;
        int braces = 0;  // a comma inside {a,b} is the glob's
        for (wchar_t c : s + L",") {
            if (c == L'{') ++braces;
            if (c == L'}' && braces > 0) --braces;
            if ((c == L',' || c == L';' || iswspace(c)) && braces == 0) {
                if (!cur.empty()) out.push_back(cur);
                cur.clear();
            } else {
                cur += c;
            }
        }
    };
    if (v->kind == Json::Str) split(Wide(v->s));
    if (v->kind == Json::Arr)
        for (const Json& x : v->a)
            if (x.kind == Json::Str) split(Wide(x.s));
    return out;
}

bool WaitIndex(int ms) {
    for (int waited = 0; !g_indexReady && waited < ms; waited += 50) Sleep(50);
    return g_indexReady;
}

// Right after the background process starts, it reads what was made while none watched: a search waits for that.
void WaitCatchUp(int ms) {
    for (int waited = 0; g_catchingUp && waited < ms; waited += 50) Sleep(50);
}

// While a drive is indexed for the first time (without Jolt), its names are missing from searches on all drives.
std::wstring IndexingNote() {
    const uint32_t mask = g_indexing;
    std::wstring s;
    for (int i = 0; i < 26; ++i)
        if (mask & (1u << i)) s += std::wstring(s.empty() ? L"" : L", ") + static_cast<wchar_t>(L'A' + i) + L": (" + Thousands(g_indexed[i]) + L" names so far)";
    if (s.empty()) return L"";
    return L"(Still indexing " + s + L" for the first time: until that ends, names there are missing. A path there is walked right away.)\n";
}

// When the index was taken: of the drive of `path`, or of every drive, as a span when they differ.
std::wstring IndexAge(const std::wstring& path = L"") {
    int64_t oldest = 0, newest = 0;
    for (const auto& v : Volumes())
        if (v->stamp && (path.empty() || towupper(path[0]) == v->letter)) {
            if (!oldest || v->stamp < oldest) oldest = v->stamp;
            if (v->stamp > newest) newest = v->stamp;
        }
    if (!oldest) return L"unknown";
    const std::wstring a = Ago(newest), b = Ago(oldest);
    return a == b ? a : L"from " + a + L" to " + b + L", by drive";
}

// Checks a folder argument: empty when fine, or what is wrong.
// What is wrong with a path given, or nothing; code: the error's kind, for programs.
std::wstring CheckFolder(const std::wstring& path, bool fileOk, std::wstring* code = nullptr) {
    auto bad = [&](const wchar_t* c, const std::wstring& why) {
        if (code) *code = c;
        return why;
    };
    if (path.size() < 3 || path[1] != L':') {
        if (path.rfind(L"\\\\", 0) != 0) return bad(L"bad_args", L"Give a full path, like C:\\Users\\me\\project.");
    }
    if (Private(Key(path))) return bad(L"private", L"That place is private: Seek doesn't look there.");
    const DWORD at = GetFileAttributesW(LongPath(path).c_str());
    if (at == INVALID_FILE_ATTRIBUTES) return bad(L"not_found", L"Not found: " + path);
    if (!fileOk && !(at & FILE_ATTRIBUTE_DIRECTORY)) return bad(L"not_a_folder", L"That is a file; give the folder it is in.");
    return L"";
}

// The Linux distros of WSL registered for this user, from the registry: asking Windows for \\wsl.localhost would start
// WSL's virtual machine. Docker's own are left out: nobody keeps files there.
const std::vector<std::wstring>& WslDistros() {
    static const std::vector<std::wstring> names = [] {
        std::vector<std::wstring> out;
        HKEY lxss;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Lxss", 0, KEY_READ, &lxss) != ERROR_SUCCESS) return out;
        wchar_t sub[256];
        for (DWORD i = 0, n = 256; RegEnumKeyExW(lxss, i, sub, &n, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; ++i, n = 256) {
            wchar_t name[256];
            DWORD size = sizeof(name);
            if (RegGetValueW(lxss, sub, L"DistributionName", RRF_RT_REG_SZ, nullptr, name, &size) == ERROR_SUCCESS && _wcsnicmp(name, L"docker-desktop", 14) != 0)
                out.push_back(name);
        }
        RegCloseKey(lxss);
        return out;
    }();
    return names;
}

// For an answer about every drive: WSL's files aren't on them, and how to look there.
std::wstring WslNote() {
    const auto& d = WslDistros();
    if (d.empty()) return L"";
    std::wstring names;
    for (const std::wstring& n : d) names += (names.empty() ? L"" : L", ") + n;
    return L"The files inside WSL (" + names + L") aren't on the drives: to look there, give path \\\\wsl.localhost\\" + d[0] +
           L"\\home (walked, not indexed; the first call starts WSL).\n";
}

// ---- find

struct Found {
    std::wstring path, key;
    bool dir = false;
    int key0 = 0;  // name score
    int rank = 0;
    int percent = 0;
    int boost = 0;
    bool whole = false;  // every word typed is in the name as it was typed, not only its letters here and there
    std::vector<std::wstring> why;
};

// How many of the best names find ranks again by what the user is doing. The same for every call, so that the pages
// asked for with offset come from one order and none is skipped or repeated; paging goes that far.
constexpr size_t kRanked = 2000;

// fn(i) for every i under n, on several threads when there are enough to be worth starting them.
template <class F>
void ForEach(size_t n, F fn) {
    const unsigned nth = n < 400 ? 1u : std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::atomic<size_t> next{0};
    auto work = [&] {
        for (size_t from; (from = next.fetch_add(64, std::memory_order_relaxed)) < n;)
            for (size_t i = from; i < std::min(n, from + 64); ++i) fn(i);
    };
    std::vector<std::thread> th;
    for (unsigned t = 1; t < nth; ++t) th.emplace_back(Inherit(work));
    work();
    for (auto& x : th) x.join();
}

// What .gitignore leaves out below a folder, and dependency and cache folders, as grep leaves them out: worked out once
// per search from the index's folders. A folder's ignore files are read only where the index lists one.
struct IgnoreMap {
    uint32_t vol = UINT32_MAX;
    std::unordered_map<uint32_t, int> chainOf;  // the folders kept below it, and their rules (in chains); not the others
    std::vector<IgnChain> chains;
    bool Hides(const Volume& v, uint32_t i) const {  // a name in the index, below the folder
        const IdxNode& nd = v.node[i];
        if (nd.dir) return !chainOf.count(i);
        const auto it = chainOf.find(nd.parent);
        if (it == chainOf.end()) return true;  // in a folder left out
        const IgnChain& c = chains[static_cast<size_t>(it->second)];
        return !c.empty() && Ignored(c, Key(NodePath(v, i)), Lower(std::wstring(v.name + nd.nameOff, nd.nameLen)), false);
    }
};

IgnoreMap MakeIgnoreMap(const Volume& v, uint32_t vol, uint32_t root, const std::wstring& rootPath) {
    IgnoreMap m;
    m.vol = vol;
    v.Kids();
    IgnChain top = IgnoresAbove(rootPath);
    AddIgnores(rootPath, top);
    m.chains.push_back(std::move(top));
    m.chainOf[root] = 0;
    struct Item {
        uint32_t node;
        std::wstring path;
        int chain;
    };
    std::vector<Item> stack{{root, rootPath, 0}};
    const auto& junk = JunkDirs();
    auto own = [](const wchar_t* n, size_t len) {  // a name that brings rules of its own
        for (const wchar_t* r : {L".gitignore", L".ignore", L".git"})
            if (wcslen(r) == len && _wcsnicmp(n, r, len) == 0) return true;
        return false;
    };
    while (!stack.empty()) {
        const Item it = std::move(stack.back());
        stack.pop_back();
        for (uint32_t k = v.kidStart[it.node]; k < v.kidStart[it.node + 1]; ++k) {
            const uint32_t c = v.kids[k];
            const IdxNode& nd = v.node[c];
            if (!nd.dir) continue;
            const std::wstring name(v.name + nd.nameOff, nd.nameLen), lower = Lower(name);
            if (junk.count(lower)) continue;
            const std::wstring path = Join(it.path, name);
            const IgnChain& rules = m.chains[static_cast<size_t>(it.chain)];
            if (!rules.empty() && Ignored(rules, Key(path), lower, true)) continue;
            int chain = it.chain;
            bool more = false;
            for (uint32_t j = v.kidStart[c]; j < v.kidStart[c + 1] && !more; ++j) more = own(v.name + v.node[v.kids[j]].nameOff, v.node[v.kids[j]].nameLen);
            if (more) {
                IgnChain next = rules;
                AddIgnores(path, next);
                m.chains.push_back(std::move(next));
                chain = static_cast<int>(m.chains.size() - 1);
            }
            m.chainOf[c] = chain;
            stack.push_back({c, path, chain});
        }
    }
    return m;
}

// rows: for a program that lists the results itself (Seek's window): that many of the best, as "D" or "F", a tab and
// the path on each line, after a line "#rows", how many match, 1 when that count is exact, and "real", "near" (close
// names, a typo) or "scattered". Nothing is read from the drive for them: the program reads what it shows.
ToolOut ToolFind(const Json& a, size_t rows = 0);

// Is this a whole file name: something, a dot, and an extension of 1 to 5 letters or digits?
bool FileNameLike(const std::wstring& s) {
    const size_t dot = s.find_last_of(L'.');
    return dot != std::wstring::npos && dot > 0 && s.size() - dot >= 2 && s.size() - dot <= 6 && s.find_first_of(L"\"*?{}!:\\/<>|") == std::wstring::npos &&
           std::all_of(s.begin() + static_cast<std::ptrdiff_t>(dot) + 1, s.end(), [](wchar_t c) { return iswalnum(c) != 0; });
}

ToolOut FindCore(const Json& a, size_t rows) {
    const std::wstring query = Trim(ArgStr(a, "query"));
    if (query.empty()) return {L"find needs a query: a name or part of one, like \"report\", \"jolt.exe\", \".blend\" or \"*.log\".", true, false, false, L"bad_args"};
    std::wstring scope = ArgStr(a, "path"), nearDir = ArgStr(a, "near");
    if (!scope.empty()) scope = Normalize(Expand(scope));
    if (!nearDir.empty()) nearDir = Normalize(Expand(nearDir));
    const int limit = ArgInt(a, "limit", 20, 1, 200), offset = ArgInt(a, "offset", 0, 0, 1000000);
    const bool summary = ArgBool(a, "summary", false);
    NameQuery q = ParseNameQuery(query);
    const std::wstring type = Lower(ArgStr(a, "type"));
    if (type == L"file" || type == L"files") q.kind = 2;
    if (type == L"folder" || type == L"folders" || type == L"dir") q.kind = 1;
    if (q.Empty() && q.kind == 0) return {L"That query only leaves things out: add a name, an extension or a wildcard.", true, false, false, L"bad_args"};
    if (!q.Names() && !q.pathParts.empty())
        return {L"\"" + query + L"\" says where to look, not what: add a name, an extension or a wildcard after the slash, like \"" + query + L"report\" or \"" +
                    query + L"*.md\".",
                true, false, false, L"bad_args"};
    std::wstring code;
    if (!scope.empty())
        if (std::wstring bad = CheckFolder(scope, false, &code); !bad.empty()) return {bad, true, false, false, code};
    // a folder doesn't need the index: one on a drive without it yet is walked
    if (!WaitIndex(scope.empty() ? 30000 : 3000) && scope.empty())
        return {L"The drive index is still loading. Try again in a few seconds.", true, false, false, L"index_loading"};
    WaitCatchUp(10000);
    std::wstring building = scope.empty() ? IndexingNote() : L"";
    LoadUsage();
    // what was created since the index was taken: all of it, or what is below the folder
    std::shared_ptr<const std::vector<AddedItem>> everything;
    std::vector<AddedItem> below;
    if (scope.empty()) {
        everything = AddedList();
    } else {
        const std::wstring scopeKey = Key(scope);
        std::lock_guard lk(g_actM);
        for (const auto& [k, x] : g_added)
            if (IsUnder(k, scopeKey)) below.push_back(x);
    }
    const std::vector<AddedItem>& added = everything ? *everything : below;
    const auto vols = Volumes();
    const size_t keep = rows ? rows : summary ? 20000 : kRanked;
    std::wstring buf;
    auto toFound = [&](const ScanOut& s) {
        std::vector<Found> all(s.best.size());
        std::vector<char> stays(s.best.size());
        ForEach(s.best.size(), [&](size_t i) {
            const Cand& c = s.best[i];
            Found& f = all[i];
            if (c.vol == UINT32_MAX) {
                f.path = added[c.node].path;
                f.dir = added[c.node].dir;
            } else {
                f.path = NodePath(*vols[c.vol], c.node);
                f.dir = vols[c.vol]->node[c.node].dir != 0;
            }
            f.key = Key(f.path);
            bool ok = !Private(f.key) && !Removed(f.key);
            for (const std::wstring& p : q.pathParts) ok = ok && f.key.find(p) != std::wstring::npos;
            for (const std::wstring& p : q.notPaths) ok = ok && !HasPathPart(f.key, p);
            f.key0 = c.key;
            f.rank = c.rank;
            f.percent = c.percent;
            stays[i] = ok;
        });
        std::vector<Found> out;
        std::unordered_set<std::wstring_view> seen;  // the keys stay where they are until the last one was looked at
        std::vector<size_t> kept;
        for (size_t i = 0; i < all.size(); ++i)
            if (seen.insert(all[i].key).second && stays[i]) kept.push_back(i);
        out.reserve(kept.size());
        for (size_t i : kept) out.push_back(std::move(all[i]));
        return out;
    };
    // is the folder in the index? (one created after it was taken, or on a drive it doesn't cover, is walked instead)
    // With names made since the index let go on that drive, a small folder is walked anyway: the index and what is
    // left of those names would give part of what is there, and say nothing of the rest.
    bool indexed = scope.empty();
    for (const auto& v : vols) {
        uint32_t n;
        if (!indexed && towupper(scope[0]) == v->letter && FindNode(*v, scope, n)) indexed = !LetGo(v->letter) || !SubtreeAtMost(*v, n, 20000);
    }
    // A part of the path asked for ("docs/"): looked at for every name that matches, not only for the best ones kept.
    // Those are the shallowest, and what is asked for is often deep: "docs/ .png" used to find nothing.
    // byNot: set when it is a !folder/ that leaves the name out (counted: an answer that every match was left out by
    // those is not one where nothing was found)
    auto inParts = [&](const std::wstring& key, bool* byNot = nullptr) {
        for (const std::wstring& p : q.pathParts)
            if (key.find(p) == std::wstring::npos) return false;
        for (const std::wstring& p : q.notPaths)
            if (HasPathPart(key, p)) {
                if (byNot) *byNot = true;
                return false;
            }
        return true;
    };
    // "!target/", "!node_modules/": one folder's name each. Then the names on the way up are compared, without making
    // the path of every name that matches: on every drive that is many, and making them took most of a second.
    std::vector<std::wstring> notNames;
    bool byNames = q.pathParts.empty() && !q.notPaths.empty();
    for (const std::wstring& p : q.notPaths) {
        if (p.size() > 2 && p.front() == L'\\' && p.back() == L'\\' && p.find(L'\\', 1) == p.size() - 1) notNames.push_back(p.substr(1, p.size() - 2));
        else byNames = false;
    }
    auto partsOf = [&](const Cand& c, bool* byNot = nullptr) {  // of a name in the index or made since; a walk looks at its own
        if ((q.pathParts.empty() && q.notPaths.empty()) || !indexed) return true;
        if (c.vol != UINT32_MAX && byNames) {
            const Volume& v = *vols[c.vol];
            int steps = 0;
            for (uint32_t n = c.node; n < v.count && steps++ < 260; n = v.node[n].parent) {
                const IdxNode& nd = v.node[n];
                for (const std::wstring& w : notNames)
                    if (nd.nameLen == w.size() && _wcsnicmp(v.name + nd.nameOff, w.c_str(), w.size()) == 0) {
                        if (byNot) *byNot = true;
                        return false;
                    }
                if (v.node[n].parent == n) break;
            }
            return true;
        }
        if (c.vol != UINT32_MAX) return inParts(Key(NodePath(*vols[c.vol], c.node)), byNot);
        return inParts(added[c.node].key.empty() ? Key(added[c.node].path) : added[c.node].key, byNot);
    };
    std::atomic<uint64_t> leftByNot{0};  // names that match, left out by a !folder/
    // Below a folder, what .gitignore leaves out there and dependency and cache folders are left out, as grep leaves them
    // out, unless ignored is true or the folder is itself in one of them. Counted, for the answer to say they are there.
    const std::wstring scopeKey0 = Key(scope);
    const std::vector<std::wstring> junkList(JunkDirs().begin(), JunkDirs().end());
    const bool follow = !scope.empty() && !ArgBool(a, "ignored", false) && !AnySegment(scopeKey0, junkList) && !RepoIgnore().Check(scope, true);
    IgnoreMap ignoreMap;
    RepoIgnore oneByOne;  // for names made since the index and for walked folders: asked one at a time, never at once
    if (follow && indexed)
        for (uint32_t vi = 0; vi < vols.size(); ++vi) {
            uint32_t n;
            if (towupper(scope[0]) == vols[vi]->letter && FindNode(*vols[vi], scope, n)) ignoreMap = MakeIgnoreMap(*vols[vi], vi, n, scope);
        }
    std::atomic<uint64_t> hidden{0};
    bool leftOut = false;  // a walk passed by a folder .gitignore leaves out, without looking inside
    auto hides = [&](const Cand& c, bool count) {
        if (!follow || !indexed) return false;
        bool h;
        if (c.vol == UINT32_MAX) {
            const AddedItem& x = added[c.node];
            const std::wstring k = x.key.empty() ? Key(x.path) : x.key;
            h = (k.size() > scopeKey0.size() && AnySegment(k.substr(scopeKey0.size()), junkList)) || oneByOne.Check(x.path, x.dir);
        } else {
            h = c.vol == ignoreMap.vol && ignoreMap.Hides(*vols[c.vol], c.node);
        }
        if (h && count) hidden.fetch_add(1, std::memory_order_relaxed);
        return h;
    };
    // letters scattered along a long name match by chance: counted apart, and shown only when nothing better is there
    std::atomic<uint64_t> scattered{0};
    auto realMatch = [&](const wchar_t* name, size_t n, bool dir, uint8_t depth, Cand& c, std::wstring& b) {
        int sc;
        if (!NameMatch(q, name, n, dir, sc, b, &c.rank)) return false;
        bool byNot = false;
        if (!partsOf(c, &byNot)) {
            if (byNot && sc * 8 > kNearFloor) leftByNot.fetch_add(1, std::memory_order_relaxed);  // a real match, not scattered letters
            return false;
        }
        if (hides(c, true)) return false;
        c.key = sc * 8 - std::min<int>(depth, 40);
        if (c.key <= kNearFloor) scattered.fetch_add(1, std::memory_order_relaxed);
        return true;
    };
    NameQuery shape = q;  // the same filters without the words, for close names
    shape.words.clear();
    const NearPattern close(q.words.size() == 1 ? q.words[0] : L"", 75);
    auto nearMatch = [&](const wchar_t* name, size_t n, bool dir, uint8_t, Cand& c, std::wstring& b) {
        int sc;
        if (!NameMatch(shape, name, n, dir, sc, b)) return false;
        thread_local std::wstring masked;  // close to the word, but not inside a hash: "cdb.exe" is in "…9238dcdb.exe"
        const bool hashed = q.words.size() == 1 && !HasDigit(q.words[0]) && MaskHashes(name, n, masked);
        const int p = NearMatch(hashed ? masked.c_str() : name, n, close);
        if (!p || !partsOf(c) || hides(c, false)) return false;
        c.percent = static_cast<int16_t>(p);
        c.key = NearScore(p, n);
        return true;
    };
    // a folder outside the index: walked, with the same scoring
    auto walkScan = [&](auto match, bool count = true) {
        ScanOut s;
        std::vector<AddedItem> walked;
        WalkTree(scope, GetTickCount64() + 4000, [&](const std::wstring& p, const WIN32_FIND_DATAW& fd) {
            const std::wstring k = Key(p);
            if (Private(k)) return false;
            const bool dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            Cand c{0, UINT32_MAX, static_cast<uint32_t>(walked.size()), 0, 0};
            const uint8_t depth = static_cast<uint8_t>(std::min<size_t>(250, std::count(p.begin(), p.end(), L'\\')));
            const bool left = follow && oneByOne.Check(p, dir);  // what .gitignore leaves out
            if (left) {
                leftOut = leftOut || dir;
                if (count && match(fd.cFileName, wcslen(fd.cFileName), dir, depth, c, buf)) hidden.fetch_add(1, std::memory_order_relaxed);
            } else if (bool byNot = false; match(fd.cFileName, wcslen(fd.cFileName), dir, depth, c, buf) && (inParts(k, &byNot) || (byNot && (leftByNot.fetch_add(1), false)))) {
                ++s.total;
                walked.push_back({p, dir, k});
                s.best.push_back(c);
            }
            return !dir || (!left && !JunkDirs().count(Lower(fd.cFileName)));
        });
        std::sort(s.best.begin(), s.best.end(), [](const Cand& x, const Cand& y) { return x.key > y.key; });
        if (s.best.size() > keep) s.best.resize(keep);
        below = std::move(walked);  // toFound reads the paths from here
        return s;
    };
    ScanOut real = indexed ? ScanIndex(vols, added, keep, scope, realMatch) : walkScan(realMatch);
    // Names made since the index were let go (more changes than are kept): below a folder, one of them may be what was
    // asked for. With nothing found, the folder is walked, as one newer than the index is.
    // Not for grep's suggestion of names like its text (indexOnly): that walk, on a big folder, took seconds for an aside.
    if (indexed && !scope.empty() && real.total == 0 && LetGo(scope[0]) && !ArgBool(a, "__index_only", false)) {
        indexed = false;
        real = walkScan(realMatch);
    }
    // How many there are: what is left to show when every match was kept; otherwise the index's count, less what was
    // dropped among the kept ones (the same path twice, private, deleted, or outside the path asked), which is about
    // right: the others weren't looked at.
    // A brace group none of whose choices is a whole word in any name: each may start a word instead, as "tooth" starts
    // "Toothbrush" and "christ" "Christmas". Second, so that {alpha,beta} still means Alpha and not Alphabet.
    if (real.total == 0 && !q.anyPhrases.empty() && !q.bracePrefix) {
        q.bracePrefix = true;
        real = indexed ? ScanIndex(vols, added, keep, scope, realMatch) : walkScan(realMatch);
        if (real.total) building += L"(None of them is a whole word in a name: these have one at the start of a word.)\n";
    }
    const bool allKept = real.best.size() >= real.total;
    const auto isGood = [](int key) { return key > kNearFloor; };
    const auto goodKept = std::count_if(real.best.begin(), real.best.end(), [&](const Cand& c) { return isGood(c.key); });
    std::vector<Found> found = toFound(real);
    // A whole file name on every drive that nothing has, with names made since the index let go: it may be one of them.
    // Looked for where those were, and this search done again with what is there. The fuzzy matches hid it: "da.jsonl",
    // made hours before, answered 32 names with its letters and not a word about the ones let go.
    const std::wstring whole = query.size() > 2 && query.front() == L'"' && query.back() == L'"' ? Key(query.substr(1, query.size() - 2)) : Key(query);
    if (scope.empty() && g_watching && LetGoAll() && q.kind != 1 && FileNameLike(whole) &&
        std::none_of(found.begin(), found.end(), [&](const Found& f) { return LeafOf(f.key) == whole; })) {
        if (!ArgBool(a, "__again", false) && FindLetGo(whole, 1500)) {
            Json again = a, yes;
            yes.kind = Json::Bool;
            yes.b = true;
            again.o.push_back({"__again", yes});
            return FindCore(again, rows);
        }
        if (!found.empty())
            building += L"(More changes came since the index was taken than are kept, so a file of that name made since may be missing here: if you know its folder, "
                        L"give it as path.)\n";
    }
    const uint64_t dropped = real.best.size() - found.size();
    const auto good = std::count_if(found.begin(), found.end(), [&](const Found& f) { return isGood(f.key0); });
    bool exact = allKept;
    uint64_t total;
    if (good > 0) {  // the scattered ones only say something when there is nothing else
        found.erase(std::remove_if(found.begin(), found.end(), [&](const Found& f) { return !isGood(f.key0); }), found.end());
        real.total -= std::min<uint64_t>(real.total, scattered.load());
        // they are kept last (best is sorted by key), so with one of them kept, every real match was
        exact = allKept || !isGood(real.best.back().key);
        total = exact ? found.size() : real.total - std::min<uint64_t>(real.total, goodKept - good);
    } else {
        total = exact ? found.size() : real.total - std::min(real.total, dropped);
    }
    // Every name that matches is in a folder the query leaves out (!target/): said as that, and no close names after it,
    // which read as if no such file were anywhere.
    if (good == 0 && leftByNot > 0) {
        if (rows) return {L"#rows\t0\t1\treal\n", false, true};
        std::wstring outs;
        for (const std::wstring& p : q.notPaths) outs += (outs.empty() ? L"!" : L", !") + p.substr(p.front() == L'\\' ? 1 : 0);
        for (wchar_t& ch : outs)
            if (ch == L'\\') ch = L'/';
        return {L"Every name like \"" + query + L"\" " + (scope.empty() ? std::wstring(L"on all drives") : L"under " + scope) + L" (" + Thousands(leftByNot) + L" of them) is in a folder the query leaves out: " + outs + L". Without those, they show.\n" + building,
                false, true};
    }
    // With no name that has the letters in order and together, what is left: names close to what was typed (a typo),
    // or else names with the letters scattered along them. Either way the answer says so.
    bool nearOnly = false;
    if (close.mistakes >= 0 && good == 0 && !summary) {
        ScanOut nearScan = indexed ? ScanIndex(vols, added, keep, scope, nearMatch) : walkScan(nearMatch, false);
        std::vector<Found> more = toFound(nearScan);
        if (!more.empty()) {  // they are what there is to page through; the scattered ones say less than they do
            nearOnly = true;
            found = std::move(more);
            total = found.size();
            exact = true;
        }
    }
    const bool scatteredOnly = good == 0 && !nearOnly && !found.empty();
    const std::wstring where = scope.empty() ? L"on all drives" : L"under " + scope;
    if (found.empty() && (hidden || leftOut) && !rows) {  // only where .gitignore leaves things out: shown from there, saying so
        Json all = a;
        Json yes;
        yes.kind = Json::Bool;
        yes.b = true;
        all.o.insert(all.o.begin(), {"ignored", yes});
        ToolOut o = ToolFind(all);
        if (o.nothing) return o;  // nothing there either: said as plainly as anywhere
        o.text = L"Nothing outside what .gitignore leaves out (and dependency and cache folders); in there:\n" + o.text;
        return o;
    }
    if (hidden)
        building += L"(" + Thousands(hidden) + (hidden == 1 ? L" more is" : L" more are") +
                    L" in what .gitignore leaves out, or in dependency and cache folders: ignored=true shows them.)\n";
    if (found.empty() && rows) return {L"#rows\t0\t1\treal\n", false, true};
    if (found.empty()) {
        // with names made since the index let go, "nothing" on every drive may not be the whole truth: say so
        const std::wstring since = scope.empty() && LetGoAll()
                                       ? L"; what was created since is watched, but more changes came than are kept, so some of those names were let"
                                         L" go, the oldest first: for one made hours ago, give its folder as path.)"
                                   : !scope.empty() && LetGo(scope[0])  // below a folder too: "watched" alone read as all of it
                                       ? L"; what was created since is watched, but more changes came than are kept, so some names made since may be"
                                         L" missing: the drive is walked again for them, within the hour.)"
                                       : L"; what was created since is watched.)";
        return {L"Nothing named like \"" + query + L"\" " + where + L". (Index taken " + IndexAge(scope) + since + L" For text inside files, use grep.\n" +
                    (scope.empty() ? WslNote() : L"") + building,
                false, true};
    }

    if (summary) {
        std::unordered_map<std::wstring, int> byFolder, byArea, byExt, byDrive;
        std::unordered_map<std::wstring, std::wstring> folderName;
        // an area: the folder three levels below the search's root (or the drive), where a pile of matches lives
        const size_t rootDepth = scope.empty() ? 0 : static_cast<size_t>(std::count(scope.begin(), scope.end(), L'\\')) - (scope.back() == L'\\' ? 1 : 0);
        for (const Found& f : found) {
            if (f.percent) continue;
            const std::wstring parent = ParentOf(f.path), pk = Key(parent);
            ++byFolder[pk];
            folderName[pk] = parent;
            size_t cut = 0, seps = 0;
            for (size_t i = 0; i < parent.size(); ++i)
                if (parent[i] == L'\\' && ++seps == rootDepth + (scope.empty() ? 4 : 3)) {
                    cut = i;
                    break;
                }
            const std::wstring area = cut ? parent.substr(0, cut) : parent;
            ++byArea[Key(area)];
            folderName[Key(area)] = area;
            ++byExt[f.dir ? L"(folders)" : (ExtOf(LeafOf(f.path)).empty() ? L"(no extension)" : ExtOf(LeafOf(f.path)))];
            ++byDrive[f.path.substr(0, 2)];
        }
        auto top = [](const std::unordered_map<std::wstring, int>& m, size_t n) {
            std::vector<std::pair<int, std::wstring>> v;
            for (const auto& [k, c] : m) v.push_back({c, k});
            std::sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
            if (v.size() > n) v.resize(n);
            return v;
        };
        std::wstring out = L"find \"" + query + L"\" " + where + L": " + (exact ? L"" : L"about ") + Thousands(total) + (total == 1 ? L" match" : L" matches") +
                           (exact ? L"" : L"; the counts below are from the best " + Thousands(found.size()) + L" by name") + L".\n";
        auto counts = [&](const std::vector<std::pair<int, std::wstring>>& v) {
            std::wstring s;
            for (const auto& [c, k] : v)
                s += L"  " + std::wstring(std::max<int>(0, 6 - static_cast<int>(std::to_wstring(c).size())), L' ') + std::to_wstring(c) + L"  " +
                     Relative(folderName[k], scope) + L"\n";
            return s;
        };
        // The folders, all of them when asked: limit says how many (8 by default), offset pages through them, the fullest
        // first. "Every folder that is an STL collection" was the top 8 of 165, with no way to the rest.
        const bool paged = a.at("limit") || offset > 0;
        const size_t perPage = paged ? static_cast<size_t>(limit) : 8, from = static_cast<size_t>(offset);
        const auto allFolders = top(byFolder, byFolder.size());
        const std::vector<std::pair<int, std::wstring>> folders(allFolders.begin() + static_cast<std::ptrdiff_t>(std::min(from, allFolders.size())),
                                                                 allFolders.begin() + static_cast<std::ptrdiff_t>(std::min(from + perPage, allFolders.size())));
        if (from == 0) {
            const auto areas = top(byArea, 10);
            out += L"By area:\n" + counts(areas);
            if (byArea.size() > areas.size()) out += L"  … and " + Thousands(byArea.size() - areas.size()) + L" more areas\n";
        }
        out += L"Most in one folder" + (from > 0 || folders.size() < allFolders.size()
                                            ? L" (" + std::to_wstring(std::min(from + 1, allFolders.size())) + L" to " + std::to_wstring(from + folders.size()) + L" of " +
                                                  Thousands(allFolders.size()) + L")"
                                            : std::wstring()) +
               L":\n" + counts(folders);
        if (from + folders.size() < allFolders.size())
            out += L"  … " + Thousands(allFolders.size() - from - folders.size()) + L" more folders: offset=" + std::to_wstring(from + folders.size()) +
                   L" for the next ones, limit for how many (up to 200 a page)\n";
        if (from > 0) return {out + building};  // a later page: only the folders
        out += L"By extension:";
        for (const auto& [c, k] : top(byExt, 12)) out += L"  " + k + L" " + Thousands(c);
        if (scope.empty()) {
            out += L"\nBy drive:";
            for (const auto& [c, k] : top(byDrive, 26)) out += L"  " + k + L" " + Thousands(c);
        }
        return {out + L"\n" + building};
    }

    // what the user is doing: things changed lately, folders used in Jolt, and the neighbourhood of `near`
    const int64_t now = NowFt();
    const std::wstring nearKey = Key(nearDir);
    const std::wstring scopeKey = Key(scope);
    const std::wstring typed = Lower(query);  // as Jolt keeps what was typed in Ctrl+P
    ForEach(found.size(), [&](size_t at) {
        Found& f = found[at];
        std::wstring_view leaf(f.key);
        while (leaf.size() > 3 && leaf.back() == L'\\') leaf.remove_suffix(1);
        leaf = leaf.substr(leaf.find_last_of(L'\\') + 1);
        f.whole = !q.words.empty() && std::all_of(q.words.begin(), q.words.end(), [&](const std::wstring& w) { return leaf.find(Lower(w)) != std::wstring_view::npos; });
        if (NoiseBelow(f.key, scopeKey)) f.boost -= 2000;  // caches, package stores, AppData: below the user's own files
        if (f.rank >= kExactName) f.why.push_back(f.rank == kExactProgram ? L"program, exact name" : L"exact name");
        else if (f.rank == kProgramName) f.why.push_back(L"program");
        if (f.percent) {
            f.why.push_back(L"close to what was typed: " + std::to_wstring(f.percent) + L"%");
            return;
        }
        uint8_t kind = 0;
        if (const int64_t t = LastActivity(f.key, &kind)) {
            const int64_t age = now - t;
            f.boost += age < kHour ? 3000 : age < kDay ? 1500 : age < 7 * kDay ? 600 : 0;
            if (age < 7 * kDay) f.why.push_back((kind == kOpened ? L"opened " : L"changed ") + Ago(t));
        }
        if (const double picked = JoltPicked(typed, f.key); picked > 0) {  // chosen in Jolt's Ctrl+P for this very text
            f.boost += static_cast<int>(std::min(5000.0, 3000.0 + 500.0 * picked));
            f.why.push_back(L"picked in Jolt for this");
        }
        if (const double h = JoltFileHeat(f.key); h > 0) {  // the file itself, opened from Jolt
            f.boost += static_cast<int>(std::min(2000.0, 600.0 + 300.0 * h));
            f.why.push_back(L"opened in Jolt");
        } else if (const double fh = JoltHeat(f.key); fh > 0) {
            f.boost += static_cast<int>(std::min(1200.0, 300.0 * fh));
            f.why.push_back(L"in a folder used in Jolt");
        }
        if (!nearKey.empty()) {
            if (IsUnder(f.key, nearKey)) {
                f.boost += 2500;
                f.why.push_back(L"inside " + LeafOf(nearDir));
            } else {
                size_t shared = 0;
                for (size_t i = 0; i < std::min(f.key.size(), nearKey.size()) && f.key[i] == nearKey[i]; ++i)
                    if (f.key[i] == L'\\') ++shared;
                if (shared > 1) f.boost += static_cast<int>(150 * (shared - 1));
            }
        }
    });
    std::stable_sort(found.begin(), found.end(), [](const Found& x, const Found& y) {
        if ((x.percent == 0) != (y.percent == 0)) return x.percent == 0;
        // a name with every word whole before one with their letters spread: what the user did lately orders each
        // group, and doesn't lift a loose match over "Boar.stl" for "boar stl"
        if (x.whole != y.whole) return x.whole;
        return x.key0 + x.boost > y.key0 + y.boost;
    });
    if (rows) {
        std::wstring out = L"#rows\t" + std::to_wstring(total) + (exact ? L"\t1\t" : L"\t0\t") + (nearOnly ? L"near" : scatteredOnly ? L"scattered" : L"real") + L"\n";
        for (const Found& f : found) out += (f.dir ? L"D\t" : L"F\t") + f.path + L"\n";
        return {out};
    }
    // gone since the index was taken: not shown, and not counted (one that can't be read is still there)
    auto exists = [](const Found& f, WIN32_FILE_ATTRIBUTE_DATA& d) { return FileInfo(f.path, d) || GetLastError() == ERROR_ACCESS_DENIED; };
    std::wstring list;
    int shown = 0, skipped = 0;  // skipped: the ones before offset
    uint64_t gone = 0;
    size_t next = 0;  // where this page ended in found
    // Letters scattered along a name: chance, most likely. A few of them, without a count that reads as many matches.
    const int pageMax = scatteredOnly && !offset ? std::min(limit, 5) : limit;
    for (; next < found.size() && shown < pageMax; ++next) {
        const Found& f = found[next];
        WIN32_FILE_ATTRIBUTE_DATA d{};
        if (!exists(f, d)) {
            ++gone;
            continue;
        }
        if (skipped < offset) {
            ++skipped;
            continue;
        }
        std::wstring line = Relative(f.path, scope);
        if (f.dir || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) line += L"\\  ·  folder";
        else if (d.dwFileAttributes) line += L"  ·  " + SizeText((static_cast<uint64_t>(d.nFileSizeHigh) << 32) | d.nFileSizeLow);
        if (d.dwFileAttributes) line += L"  ·  modified " + Ago(Ft(d.ftLastWriteTime));
        if (!f.why.empty()) {
            line += L"  ·  ";
            for (size_t i = 0; i < f.why.size(); ++i) line += (i ? L", " : L"") + f.why[i];
        }
        list += line + L"\n";
        ++shown;
    }
    // Is there a next one in the list? Looked for only that far: checking a file the disk hasn't cached reads it, and
    // checking them all took most of a second on a hard drive. So the count can drop by one when a later page finds a
    // file deleted while Seek wasn't running (the ones deleted while it runs are left out already).
    bool hasNext = false;
    for (; next < found.size() && !hasNext; ++next) {
        WIN32_FILE_ATTRIBUTE_DATA d{};
        if (exists(found[next], d)) hasNext = true;
        else ++gone;
    }
    const uint64_t matches = total - std::min(total, gone);
    const uint64_t after = matches - std::min<uint64_t>(matches, static_cast<uint64_t>(skipped) + shown);  // after this page
    const std::wstring count = (exact ? L"" : L"about ") + Thousands(matches) + (matches == 1 ? L" match" : L" matches");
    std::wstring head = L"find \"" + query + L"\" " + where + (scope.empty() ? L"" : L" (paths relative to it, subfolders included)") + L": ";
    if (!shown) {
        // the index had names like it, all gone from the disk since: said as what it is, not as if the one asked for were
        if (!skipped && !offset)
            return {L"Nothing named like \"" + query + L"\" " + where + L". (The index had " + Thousands(gone) + (gone == 1 ? L" name" : L" names") +
                        L" like it that aren't on the disk any more. For text inside files, use grep.)",
                    false, true};
        if (after) return {head + count + L"; paging goes through the best " + Thousands(kRanked) + L" by name, and offset " + std::to_wstring(offset) +
                           L" is past them. Narrow the query, add path, or use summary for counts.\n" + building};
        return {head + count + L", so offset " + std::to_wstring(offset) + L" is past the last one.\n" + building};
    }
    if (scatteredOnly && !skipped) {
        std::wstring out = L"Nothing named like \"" + query + L"\" " + where + L". Some names have its letters scattered along them, most likely by chance" +
                           (after ? L"; the first " + std::to_wstring(shown) : std::wstring()) + L":\n" + list;
        if (after && hasNext) out += L"(More like these: offset=" + std::to_wstring(shown) + L".)\n";
        return {out + building, false, true};
    }
    // a whole file name typed ("cdb.exe") that no name is: said first, before the names that only have its letters
    const std::wstring& one = q.words.size() == 1 ? q.words[0] : query;
    const bool fileName = q.words.size() == 1 && FileNameLike(one);
    const bool named = std::any_of(found.begin(), found.end(), [](const Found& f) { return f.rank >= kExactName; });
    if (nearOnly) head += L"no name has those letters in order; these are close (typo-tolerant)";
    else if (scatteredOnly) head += L"no name has those letters together; these have them scattered along the name (" + count + L")";
    else if (fileName && !named && !skipped) head += L"nothing is named \"" + one + L"\"; these have its letters in that order (" + count + L")";
    else head += count;
    if (skipped) head += L", " + std::to_wstring(skipped + 1) + L" to " + std::to_wstring(skipped + shown);
    else if (after && !nearOnly) head += L", the best " + std::to_wstring(shown);
    head += L":\n";
    std::wstring tail;
    if (after) {
        tail = L"(" + Thousands(after) + (nearOnly ? L" more close names" : L" more");
        if (hasNext) tail += L": offset=" + std::to_wstring(skipped + shown) + L" for the next ones" + (nearOnly ? L"" : L"; or narrow the query, add path, or use summary for counts");
        else tail += L" past the best " + Thousands(kRanked) + L" by name: narrow the query, add path, or use summary for counts";
        tail += L".)\n";
    }
    return {head + list + tail + building};
}

// ---- grep

// The first sign of a regex in a pattern, or empty: when the literal text matches nothing, it is tried as one, since
// an agent that wrote a|b most likely forgot regex: true. A backslash right after a letter or a digit is a path's
// (src\bin, C:\data, me\.ssh), not a sign; before a bracket or a quantifier it is one wherever it is, since no
// name starts with those in a path anyone types (var\("NAME", items\[0\]).
std::wstring RegexSign(const std::wstring& p) {
    if (p.find(L'|') != std::wstring::npos) return L"|";
    for (const wchar_t* s : {L".*", L".+", L".?", L"(?:"})
        if (p.find(s) != std::wstring::npos) return s;
    bool icase = false;  // an inline flag group, "(?i)"
    if (TakeInlineFlags(p, icase).size() != p.size()) return p.substr(0, p.find(L')') + 1);
    for (const wchar_t* s : {L"\\(", L"\\)", L"\\[", L"\\]", L"\\{", L"\\}", L"\\|", L"\\?", L"\\*", L"\\+"})
        if (p.find(s) != std::wstring::npos) return s;
    // \. always: "self\.foo" is how an escaped dot is written, and a literal path seldom has one ("repo\.git" as a regex
    // matches what it says anyway). \d \w \s \b after a letter only with a quantifier: "src\data" is a path.
    if (p.find(L"\\.") != std::wstring::npos) return L"\\.";
    for (const wchar_t* s : {L"\\d", L"\\w", L"\\s", L"\\b"})
        for (size_t at = p.find(s); at != std::wstring::npos; at = p.find(s, at + 1))
            if (at == 0 || !iswalnum(p[at - 1]) || (at + 2 < p.size() && wcschr(L"+*?{", p[at + 2]))) return s;
    if (p.size() > 1 && p[0] == L'^') return L"^";
    if (p.size() > 1 && p.back() == L'$') return L"$";
    if (const size_t o = p.find(L'['); o != std::wstring::npos && p.find(L']', o + 2) != std::wstring::npos) return L"[ ]";
    return L"";
}

// Is a drive a spinning disk? Its first reads are slow (seeks), which an answer can say. Asked once per drive.
bool HardDisk(wchar_t letter) {
    static std::mutex m;
    static int known[26] = {};  // 0 not asked, 1 a hard disk, 2 not one
    const int i = static_cast<int>(towupper(letter)) - L'A';
    if (i < 0 || i >= 26) return false;
    std::lock_guard lk(m);
    if (!known[i]) {
        known[i] = 2;
        wchar_t dev[] = L"\\\\.\\X:";
        dev[4] = static_cast<wchar_t>(L'A' + i);
        const HANDLE h = CreateFileW(dev, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            STORAGE_PROPERTY_QUERY sq{StorageDeviceSeekPenaltyProperty, PropertyStandardQuery, {0}};
            DEVICE_SEEK_PENALTY_DESCRIPTOR d{};
            DWORD got = 0;
            if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &sq, sizeof(sq), &d, sizeof(d), &got, nullptr) && got >= sizeof(d) && d.IncursSeekPenalty) known[i] = 1;
            CloseHandle(h);
        }
    }
    return known[i] == 1;
}

void SetStr(Json& j, const char* key, const std::wstring& v) {
    for (auto& [k, x] : j.o)
        if (k == key) {
            x.kind = Json::Str;
            x.s = Utf8(v);
            return;
        }
    Json x;
    x.kind = Json::Str;
    x.s = Utf8(v);
    j.o.push_back({key, std::move(x)});
}

// find, with what agents write in a query that isn't a filter: "path:C:\x" (or "in:") is taken as the folder, as if
// given as path; another "word:" stays in the name looked for, and the answer says it isn't a filter.
ToolOut ToolFind(const Json& a, size_t rows) {
    const std::wstring query = ArgStr(a, "query");
    std::wstring rest, folder, unknown;
    for (size_t i = 0; i < query.size();) {
        if (iswspace(query[i])) {
            rest += query[i++];
            continue;
        }
        size_t j = i;
        bool quoted = false;
        int braces = 0;
        for (; j < query.size() && (quoted || braces || !iswspace(query[j])); ++j) {
            if (query[j] == L'"') quoted = !quoted;
            else if (query[j] == L'{') ++braces;
            else if (query[j] == L'}' && braces) --braces;
        }
        const std::wstring t = query.substr(i, j - i);
        i = j;
        const size_t colon = t.find(L':');
        const std::wstring pre = colon == std::wstring::npos ? L"" : Lower(t.substr(0, colon));
        const bool named = pre.size() >= 2 && std::all_of(pre.begin(), pre.end(), [](wchar_t c) { return iswalpha(c) != 0; });
        if (named && (pre == L"path" || pre == L"in") && colon + 1 < t.size()) {
            folder = t.substr(colon + 1);
            if (folder.size() >= 2 && folder.front() == L'"' && folder.back() == L'"') folder = folder.substr(1, folder.size() - 2);
            continue;
        }
        if (named && pre != L"ext" && pre != L"type") unknown += (unknown.empty() ? L"\"" : L", \"") + pre + L":\"";
        rest += t;
    }
    if (folder.empty() && unknown.empty()) return FindCore(a, rows);
    Json b = a;
    std::wstring note;
    if (!folder.empty()) {
        if (Trim(rest).empty())
            return {L"\"path:" + folder + L"\" in the query is the folder: add what to look for, and give the folder as path.", true, false, false, L"bad_args"};
        SetStr(b, "query", Trim(rest));
        if (ArgStr(a, "path").empty()) {
            SetStr(b, "path", folder);
            note += L"(\"path:\" in the query was taken as path.)\n";
        } else {
            note += L"(\"path:\" in the query was left out: path is given.)\n";
        }
    }
    if (!unknown.empty())
        note += L"(" + unknown + L" in the query " + (unknown.find(L',') == std::wstring::npos ? L"isn't a filter" : L"aren't filters") +
                L" (those are ext: and type:; give a folder as path): it was looked for in the names as typed.)\n";
    ToolOut o = FindCore(b, rows);
    if (!rows && !o.error) o.text = note + o.text;
    return o;
}

// Is a match's path a part inside a package (model.3mf, then the part)?
bool InPackage(const std::wstring& path) {
    const std::wstring k = Key(path);
    for (const std::wstring& e : PackageExts())
        if (k.find(e + L"\\") != std::wstring::npos) return true;
    return false;
}

// grep with globs that are all names (*.gradle, Cargo.toml, capacitor.config.*): the files that have them, from the
// drive index, so the folder isn't walked to find them. On a 1 TB hard disk the walk stopped at a 30 s budget after
// 282 files; the index names them at once. Left out as a walk leaves them out: what .gitignore leaves out, dependency
// and cache folders, private places. nullptr when the index can't say: a folder it hasn't got, a glob on the path, or a
// folder inside a dependency folder (walked as it always was). Where names made since the index were let go on that
// drive, a small folder is walked (as find does), but a big one still comes from the index, and the answer says what
// may be missing: walking a whole hard disk for the few names made in the last hours took the whole budget.
std::shared_ptr<const std::vector<std::wstring>> IndexPick(const GrepQuery& q, size_t* keptNames = nullptr) {
    // only where the watchers keep the index current: on its own (seek --cli), it doesn't know what was made since
    if (q.include.empty() || !g_watching || q.root.size() < 3 || q.root[1] != L':') return nullptr;
    for (const std::wstring& g : q.include)
        if (g.find(L'\\') != std::wstring::npos) return nullptr;
    // right after a start the indexes take about a second to load, and the journals to be read: worth it, a walk isn't
    // at most half the budget each, which is the whole call's: a 3 s grep waited 15 s for a background process just started
    const int half = static_cast<int>(std::min<uint64_t>(q.budgetMs / 2, 10000));
    if (!WaitIndex(std::min(5000, half))) return nullptr;
    WaitCatchUp(half);
    const wchar_t letter = static_cast<wchar_t>(towupper(q.root[0]));
    const std::wstring rootKey = Key(q.root);
    const std::vector<std::wstring> junkList(JunkDirs().begin(), JunkDirs().end());
    if (!q.ignored && AnySegment(rootKey, junkList)) return nullptr;
    const auto vols = Volumes();
    for (uint32_t vi = 0; vi < vols.size(); ++vi) {
        const Volume& v = *vols[vi];
        uint32_t root;
        if (v.letter != letter || !FindNode(v, q.root, root) || !v.node[root].dir) continue;
        if (LetGo(letter) && SubtreeAtMost(v, root, 20000)) return nullptr;  // small: a walk has everything, quickly
        IgnoreMap im;
        if (!q.ignored) im = MakeIgnoreMap(v, vi, root, q.root);
        const size_t relAt = rootKey.size() + (rootKey.back() == L'\\' ? 0 : 1);
        auto out = std::make_shared<std::vector<std::wstring>>();
        auto take = [&](const std::wstring& path, const std::wstring& nameKey) {
            const std::wstring key = Key(path);
            if (Private(key) || Removed(key) || !GlobsPass(q, nameKey, key.substr(std::min(key.size(), relAt)))) return;
            out->push_back(path);
        };
        std::vector<uint32_t> stack{root};
        while (!stack.empty()) {
            const uint32_t x = stack.back();
            stack.pop_back();
            for (uint32_t k = v.kidStart[x]; k < v.kidStart[x + 1]; ++k) {
                const uint32_t c = v.kids[k];
                const IdxNode& nd = v.node[c];
                if (nd.dir) {
                    if (q.ignored || im.chainOf.count(c)) stack.push_back(c);
                    continue;
                }
                if (keptNames) ++*keptNames;  // a name grep would search with no glob: what keeping the folder means
                const std::wstring nameKey = Lower(std::wstring(v.name + nd.nameOff, nd.nameLen));
                bool named = false;  // the include globs first: they leave out nearly every name, without making its path
                for (const std::wstring& g : q.include) named = named || GlobMatch(g.c_str(), nameKey.c_str());
                if (!named || (!q.ignored && im.Hides(v, c))) continue;
                take(NodePath(v, c), nameKey);
            }
        }
        // made since the index was taken
        RepoIgnore oneByOne;
        std::vector<std::wstring> since;
        {
            std::lock_guard lk(g_actM);
            for (const auto& [k, x] : g_added)
                if (!x.dir && IsUnder(k, rootKey) && k.size() > rootKey.size()) since.push_back(x.path);
        }
        for (const std::wstring& p : since) {
            const std::wstring key = Key(p);
            if (!q.ignored && (AnySegment(key.substr(rootKey.size()), junkList) || oneByOne.Check(p, false))) continue;
            take(p, Lower(LeafOf(p)));
        }
        std::sort(out->begin(), out->end(), [](const std::wstring& a, const std::wstring& b) { return WalkBefore(a, b); });
        out->erase(std::unique(out->begin(), out->end(), [](const std::wstring& a, const std::wstring& b) { return Key(a) == Key(b); }), out->end());
        // What the user worked on lately first: under a time budget, the folders where something changed in the last
        // 30 days come before the rest, the newest first (in a user's folder, a project touched yesterday before the
        // tool caches). warm: each folder below the root, by key, and the newest change below it.
        std::unordered_map<std::wstring, int64_t> warm;
        {
            const int64_t from = NowFt() - 30 * kDay;
            std::lock_guard lk(g_actM);
            for (const auto& [k, x] : g_act) {
                if (x.time < from || !IsUnder(k, rootKey)) continue;
                for (std::wstring d = ParentOf(k); d.size() > rootKey.size(); d = ParentOf(d)) {
                    int64_t& t = warm[d];
                    if (t >= x.time) break;  // and so are the folders above it
                    t = x.time;
                }
            }
        }
        if (!warm.empty()) {
            auto warmth = [&](const std::wstring& path) {  // of the nearest folder on its way with a change below it
                for (std::wstring d = ParentOf(Key(path)); d.size() > rootKey.size(); d = ParentOf(d))
                    if (const auto it = warm.find(d); it != warm.end()) return it->second;
                return int64_t{0};
            };
            std::vector<std::pair<int64_t, size_t>> order(out->size());
            for (size_t i = 0; i < out->size(); ++i) order[i] = {warmth((*out)[i]), i};
            std::stable_sort(order.begin(), order.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
            std::vector<std::wstring> sorted;
            sorted.reserve(out->size());
            for (const auto& [t, i] : order) sorted.push_back(std::move((*out)[i]));
            out->swap(sorted);
        }
        return out;
    }
    return nullptr;
}

// rows: for a program that lists the matches itself (the pipe's __grep_rows): a line "#rows", the files with matches,
// the matching lines, 1 when not all of them are listed, and how it searched (asked, nocase, regex); then one line per
// match: the path, the line, the column and the line's text (a long one around the match), tab-separated.
ToolOut ToolGrep(const Json& a, bool rows = false) {
    const auto started = std::chrono::steady_clock::now();
    GrepQuery q;
    q.pattern = ArgStr(a, "pattern");
    if (q.pattern.empty()) return {L"grep needs a pattern: the text to look for.", true, false, false, L"bad_args"};
    q.root = ArgStr(a, "path");
    if (q.root.empty()) return {L"grep needs a path: the folder (or file) to search in. To find files by name anywhere, use find.", true, false, false, L"bad_args"};
    q.root = Normalize(Expand(q.root));
    if (std::wstring code, bad = CheckFolder(q.root, true, &code); !bad.empty()) return {bad, true, false, false, code};
    q.regex = ArgBool(a, "regex", false);
    q.without = ArgStr(a, "without");
    const std::wstring cs = Lower(ArgStr(a, "case"));
    bool upper = false;
    for (wchar_t c : q.pattern) upper |= iswupper(c) != 0;
    q.ignoreCase = cs == L"insensitive" || (cs != L"sensitive" && !upper);
    for (const std::wstring& given : ArgList(a, "glob"))
        for (std::wstring g : ExpandBraces(given)) {
            std::replace(g.begin(), g.end(), L'/', L'\\');
            g = Lower(g);
            if (g.size() > 1 && g[0] == L'!') q.exclude.push_back(g.substr(1));
            else q.include.push_back(g);
        }
    const int around = ArgInt(a, "context", 1, 0, 5);  // both sides; before and after set one each, further
    q.context.before = rows ? 0 : ArgInt(a, "before", around, 0, 200);
    q.context.after = rows ? 0 : ArgInt(a, "after", around, 0, 200);
    q.context.block = !rows && ArgBool(a, "block", false);
    q.context.indent = !rows;  // the protocol's rows keep their lines without it (PROTOCOL.md)
    q.perFile = rows ? ArgInt(a, "per_file", 100, 1, 10000) : ArgInt(a, "per_file", 5, 1, 200);
    q.documents = ArgBool(a, "documents", true);
    q.hidden = ArgBool(a, "hidden", false);
    q.ignored = ArgBool(a, "ignored", false);
    q.large = ArgBool(a, "large", false);
    q.budgetMs = static_cast<uint64_t>(ArgInt(a, "time_budget_ms", 6000, 500, 60000));
    const int limit = rows ? ArgInt(a, "limit", 2000, 1, 100000) : ArgInt(a, "limit", 30, 1, 300), offset = ArgInt(a, "offset", 0, 0, 1000000);
    const bool summary = ArgBool(a, "summary", false);
    const bool isFile = !(GetFileAttributesW(LongPath(q.root).c_str()) & FILE_ATTRIBUTE_DIRECTORY);
    const std::wstring base = isFile ? ParentOf(q.root) : q.root;

    if (!isFile && (q.hidden || q.ignored || !CacheHas(q.root))) {  // kept in memory (which has neither): answered from there
        // Picked from the index, a folder is still kept in memory afterwards when it is one a walk would keep (not a
        // drive's root, and not too big): on a hard disk the first read of 360 files took 20 s with builds running,
        // and their cache was soon gone again; the next searches come from memory instead.
        size_t kept = 0;
        q.picked = IndexPick(q, &kept);
        q.keepAfter = q.picked && q.root.size() > 3 && kept <= 100000;
    }
    // the budget is the whole call's: what picking the files took comes out of it (on a hard disk it took 18 s)
    const uint64_t asked = q.budgetMs, spent = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    q.budgetMs = std::max<uint64_t>(500, asked > spent ? asked - spent : 0);
    // A literal with | between plain texts ("Foo|Bar|Baz"): searched in one walk as the regex of those texts, which finds
    // every line the literal would and the ones each text is on; then the literal's own lines, when there are some.
    // Searched as typed first and as a regex after, a walk that ran out of time never got to the regex: on a hard disk,
    // the literal took the whole budget, found nothing, and the answer only said | is a regex sign.
    const std::wstring sign = q.regex ? L"" : RegexSign(q.pattern);
    bool oneWalk = false;
    if (sign == L"|") {
        const std::vector<std::wstring> alts = PlainAlternatives(q.pattern);
        oneWalk = alts.size() > 1 && std::none_of(alts.begin(), alts.end(), [](const std::wstring& x) { return x.empty(); });
    }
    GrepQuery asRegex = q;
    asRegex.regex = oneWalk;
    GrepResult r = RunGrep(oneWalk ? asRegex : q);
    if (!r.error.empty()) return {r.error, true, false, false, L"bad_args"};  // a regex that doesn't parse, mostly
    std::wstring note, how = L"asked";
    if (oneWalk && !r.files.empty()) {  // the lines with the literal text, if any: that is what was typed
        const std::wstring lit = q.ignoreCase ? Lower(q.pattern) : q.pattern;
        std::vector<FileHits> literal;
        for (const FileHits& f : r.files) {
            FileHits k = f;
            k.lines.clear();
            for (const LineHit& h : f.lines)
                if ((q.ignoreCase ? Lower(h.text) : h.text).find(lit) != std::wstring::npos) k.lines.push_back(h);
            k.matches = static_cast<int>(k.lines.size());
            if (k.matches) literal.push_back(std::move(k));
        }
        if (!literal.empty()) {
            r.files = std::move(literal);
        } else {
            note = L"No match for the literal text; | is a regex sign, so as a regex (regex: true):\n";
            how = L"regex";
        }
    }
    if (r.files.empty() && !q.ignoreCase && !q.regex && !r.timedOut) {  // the exact case said no: what ignoring it finds (not after a cut: a second budget)
        GrepQuery q2 = oneWalk ? asRegex : q;
        q2.ignoreCase = true;
        GrepResult r2 = RunGrep(q2);
        if (!r2.files.empty()) {
            note = oneWalk ? L"No match with that exact case; ignoring case, and as a regex (| is a regex sign):\n" : L"No match with that exact case; ignoring case:\n";
            how = oneWalk ? L"regex" : L"nocase";
            r = std::move(r2);
        }
    }
    std::wstring regexMiss;  // what trying it as a regex said, when that found nothing either
    if (oneWalk && r.files.empty()) regexMiss = L"Nothing as a regex either (| is a regex sign).\n";
    if (r.files.empty() && !sign.empty() && !r.timedOut && !oneWalk) {  // the literal text said no: what it finds as a regex
        GrepQuery q2 = q;
        q2.regex = true;
        GrepResult r2 = RunGrep(q2);
        if (!r2.error.empty()) regexMiss = L"Tried as a regex too (" + sign + L" is a regex sign): " + r2.error + L"\n";
        else if (r2.files.empty()) regexMiss = L"Nothing as a regex either (" + sign + L" is a regex sign).\n";
        else {
            note = L"No match for the literal text; " + sign + L" is a regex sign, so as a regex (regex: true):\n";
            how = L"regex";
            r = std::move(r2);
        }
    }
    uint64_t lines = 0;
    for (const FileHits& f : r.files) lines += f.matches;
    if (rows) {
        std::wstring out;
        bool cut = r.timedOut;
        int n = 0;
        for (const FileHits& f : r.files) {
            cut = cut || f.matches > static_cast<int>(f.lines.size());
            for (const LineHit& h : f.lines) {
                if (n >= limit) {
                    cut = true;
                    break;
                }
                std::wstring t = h.text;
                std::replace(t.begin(), t.end(), L'\t', L' ');
                out += f.path + L"\t" + std::to_wstring(h.line) + L"\t" + std::to_wstring(h.col) + L"\t" + t + L"\n";
                ++n;
            }
        }
        return {L"#rows\t" + std::to_wstring(r.files.size()) + L"\t" + std::to_wstring(lines) + (cut ? L"\t1\t" : L"\t0\t") + how + L"\n" + out, false,
                r.files.empty(), r.timedOut};
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    const std::wstring budget = asked % 1000 ? std::to_wstring(asked / 1000) + L"." + std::to_wstring(asked % 1000 / 100) + L" s"
                                             : std::to_wstring(asked / 1000) + L" s";
    std::wstring head = L"grep \"" + q.pattern + L"\"" + (q.without.empty() ? L"" : L" without \"" + q.without + L"\"") + L" in " + q.root + L": " + Thousands(lines) +
                        (lines == 1 ? L" matching line" : L" matching lines") +
                        L" in " + Thousands(r.files.size()) + (r.files.size() == 1 ? L" file" : L" files") + L" (searched " + Thousands(r.searched) +
                        (r.searched == 1 ? L" file" : L" files") + (r.picked ? L" named like the globs, from the index" : L"") + (r.docs ? L", " + Thousands(r.docs) + (r.docs == 1 ? L" of them a document" : L" of them documents") : L"") +
                        L" in " + Thousands(static_cast<uint64_t>(ms)) + L" ms" +
                        (r.fromMemory ? L", read from Seek's memory, not the drive"
                         : ms > 1000 && (!r.picked || q.keepAfter) && HardDisk(q.root[0]) ? L", the first read from a hard disk: the folder is being read into memory for the next searches"
                         : ms > 1000 && HardDisk(q.root[0]) ? L", read from a hard disk"
                                                                         : L"") +
                        L").\n";
    std::wstring tail;
    if (r.picked && LetGo(q.root[0]))  // the index, and what is left of the names made since: what may be missing
        tail += L"More changes came on " + q.root.substr(0, 2) + L" since its index (" + IndexAge(q.root) +
                L") than are kept, so a file named like the globs made in that time may be missing: give its folder as path to walk it.\n";
    if (r.timedOut) {
        // the kinds of file most met: a glob to one of them is the likeliest way to fit in the budget
        std::vector<std::pair<int, std::wstring>> kinds;
        for (const auto& [ext, c] : r.kinds)
            if (!ext.empty()) kinds.push_back({c, ext});
        std::sort(kinds.begin(), kinds.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        std::wstring most;
        for (size_t i = 0; i < kinds.size() && i < 4; ++i) most += (i ? L", *" : L"*") + kinds[i].second + L" " + Thousands(kinds[i].first);
        // where the rest is: the folders the walk didn't reach, two levels below the path, the fullest first
        std::unordered_map<std::wstring, std::pair<std::wstring, int>> left;
        std::unordered_map<std::wstring, bool> hiddenSeen;  // folders looked at, by key: hidden or not
        for (const std::wstring& d : r.notReached) {
            std::wstring rel = Relative(d, q.root);
            if (rel == L"." || rel == d) continue;
            const size_t a = rel.find(L'\\'), b = a == std::wstring::npos ? a : rel.find(L'\\', a + 1);
            if (b != std::wstring::npos) rel = rel.substr(0, b);
            // a hidden folder isn't one the time didn't reach: it was left out, and the answer says so below (once
            // per group, two folders at most: cheap)
            if (!q.hidden) {
                bool hidden = false;
                for (const std::wstring& part : {a == std::wstring::npos ? rel : rel.substr(0, a), rel}) {
                    const std::wstring dir = Join(q.root, part), key = Key(dir);
                    auto it = hiddenSeen.find(key);
                    if (it == hiddenSeen.end()) {
                        const DWORD at = GetFileAttributesW(LongPath(dir).c_str());
                        it = hiddenSeen.emplace(key, at != INVALID_FILE_ATTRIBUTES && (at & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))).first;
                        if (it->second) r.hiddenDirs.push_back(dir);
                    }
                    if ((hidden = it->second)) break;
                }
                if (hidden) continue;
            }
            auto& x = left[Key(rel)];
            x.first = rel;
            ++x.second;
        }
        std::vector<std::pair<int, std::wstring>> rest;
        for (const auto& [k, x] : left) rest.push_back({x.second, x.first});
        std::sort(rest.begin(), rest.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
        std::wstring notReached;
        for (size_t i = 0; i < rest.size() && i < 5; ++i) notReached += (i ? L", " : L"") + rest[i].second;
        if (rest.size() > 5) notReached += L", and " + Thousands(rest.size() - 5) + L" more";
        const bool hard = HardDisk(q.root[0]) && !r.fromMemory;
        const std::wstring how = (notReached.empty() ? std::wstring() : L"Not reached: " + notReached + L". ") +
                                 (hard ? L"On a hard disk the first read of a folder is slow: a search again soon is faster, as Windows keeps "
                                         L"what was read. "
                                       : L"") +
                                 L"Narrow path, or glob to the kind of file" + (most.empty() ? std::wstring() : L" (the most met: " + most + L")") +
                                 L", or raise time_budget_ms.\n";
        if (r.files.empty())  // said first: "0 matching lines" alone reads as none there
            head = L"grep \"" + q.pattern + L"\" in " + q.root + L": stopped at the time budget (" + budget + L") before finding a match, after " +
                   Thousands(r.searched) + (r.searched == 1 ? L" file" : L" files") + L" in " + Thousands(static_cast<uint64_t>(ms)) +
                   L" ms. Not everything was searched: there may be matches in the rest. " + how;
        else
            tail += L"Stopped at the time budget (" + budget + L"): not everything was searched. " + how;
    }
    // hidden folders left out (AppData in a user's folder): named, with the way in. Not .git and the like, hidden on
    // purpose and of no one's interest.
    if (!q.hidden && !r.hiddenDirs.empty()) {
        std::vector<std::wstring> names;
        std::unordered_set<std::wstring> seen;
        for (const std::wstring& d : r.hiddenDirs) {
            const std::wstring leaf = LeafOf(d);
            if (leaf.empty() || leaf[0] == L'.' || leaf[0] == L'$' || JunkDirs().count(Lower(leaf))) continue;
            const std::wstring rel = Relative(d, base);
            if (seen.insert(Key(rel)).second) names.push_back(rel);
        }
        std::sort(names.begin(), names.end(), [](const std::wstring& x, const std::wstring& y) { return x.size() != y.size() ? x.size() < y.size() : x < y; });
        std::wstring list;
        for (size_t i = 0; i < names.size() && i < 4; ++i) list += (i ? L", " : L"") + names[i];
        if (names.size() > 4) list += L", and " + Thousands(names.size() - 4) + L" more";
        if (!list.empty()) tail += L"Hidden folders were left out (" + list + L"): hidden: true searches them too.\n";
    }
    // ignored: true on a folder that is itself left out: it was searched as asked without it, and kept in memory after
    if (q.ignored && ms > 1000 && !isFile && (RepoIgnore().Check(q.root, true) || AnySegment(Key(q.root), std::vector<std::wstring>(JunkDirs().begin(), JunkDirs().end()))))
        tail += L"(This folder is itself in what .gitignore leaves out, so it is searched without ignored too, and then kept in memory for the next "
                L"searches; ignored: true also takes what is left out inside it, and isn't kept.)\n";
    if (!r.noFilter.empty()) {
        std::wstring kinds;
        int n = 0;
        for (const auto& [ext, c] : r.noFilter) {
            kinds += (kinds.empty() ? L"" : L", ") + ext;
            n += c;
        }
        tail += Thousands(n) + L" documents (" + kinds + L") couldn't be read: no text filter for them on this PC.\n";
    }
    if (r.big) {  // passed over for their size: named, so that a search of a log doesn't look complete when it isn't
        std::wstring names;
        for (const auto& [p, size] : r.bigFiles) names += (names.empty() ? L"" : L", ") + Relative(p, base) + L" (" + SizeText(size) + L")";
        tail += Thousands(r.big) + (r.big == 1 ? L" file over 16 MB wasn't read: " : L" files over 16 MB weren't read: ") + names +
                (r.big > r.bigFiles.size() ? L", …" : L"") + L" (large: true reads them, in parts).\n";
    }
    if (r.base64)
        tail += Thousands(r.base64) + (r.base64 == 1 ? L" match was" : L" matches were") +
                L" inside long base64 runs (images or files embedded in the text), and left out as chance.\n";
    if (r.unreadable) {
        std::wstring names;
        for (const std::wstring& p : r.unreadableFiles) names += (names.empty() ? L"" : L", ") + Relative(p, base);
        tail += Thousands(r.unreadable) + (r.unreadable == 1 ? L" file couldn't be read" : L" files couldn't be read") +
                L" (in use by another program, or no permission): " + names + (r.unreadable > r.unreadableFiles.size() ? L", …" : L"") + L".\n";
    }
    if (r.files.empty()) {
        std::wstring out = head + tail;
        if (!r.searched && !r.timedOut && !r.big && !r.unreadable && r.noFilter.empty()) {  // nothing was even looked at: why
            const bool globs = !q.include.empty() || !q.exclude.empty();
            out += std::wstring(L"Nothing was searched: ") +
                   (isFile ? L"that file is binary" : r.binaries ? (globs ? L"every file the glob kept is binary" : L"every file there is binary")
                                                                   : (globs ? L"the glob left every file out" : L"no file there")) +
                   L".\n";
        }
        if (!sign.empty()) {  // not a file's name
            out += regexMiss.empty() ? sign + L" is a regex sign: pass regex: true to use it as one.\n" : regexMiss;
            return {out, false, true, r.timedOut};
        }
        if (q.pattern.find_first_of(L" \\/") == std::wstring::npos && g_indexReady) {  // maybe it is a file's name
            Json fa;
            fa.kind = Json::Obj;
            Json qv, pv, lv, io;
            qv.kind = pv.kind = Json::Str;
            qv.s = Utf8(q.pattern);
            pv.s = Utf8(base);
            lv.kind = Json::Num;
            lv.n = 5;
            io.kind = Json::Bool;
            io.b = true;
            fa.o = {{"query", qv}, {"path", pv}, {"limit", lv}, {"__index_only", io}};
            ToolOut names = ToolFind(fa);
            if (!names.error && names.text.rfind(L"Nothing", 0) != 0) out += L"No text matches, but some names look like it:\n" + names.text;
        }
        return {out, false, true, r.timedOut};
    }
    if (summary) {
        std::vector<const FileHits*> v;
        for (const FileHits& f : r.files) v.push_back(&f);
        std::stable_sort(v.begin(), v.end(), [](const FileHits* x, const FileHits* y) { return x->matches > y->matches; });
        std::wstring out = note + head + L"Most matches:\n";
        for (size_t i = 0; i < v.size() && i < 40; ++i)
            out += L"  " + std::to_wstring(v[i]->matches) + L"  " + Relative(v[i]->path, base) + (v[i]->doc ? (InPackage(v[i]->path) ? L"  (inside the package)" : L"  (document)") : L"") + L"\n";
        if (v.size() > 40) out += L"  … and " + Thousands(v.size() - 40) + L" more files\n";
        return {out + tail, false, false, r.timedOut};
    }
    std::wstring body;
    int index = 0, shown = 0;
    for (const FileHits& f : r.files) {
        // Matches close together share their context: each line once, a matching one with ':' (and its windows) even
        // as another's context, and -- between groups that don't touch, the way ripgrep does.
        std::unordered_map<int, const LineHit*> hits;
        for (const LineHit& h : f.lines) hits[h.line] = &h;
        std::wstring block;
        int last = 0;  // the last line written for this file
        auto put = [&](int n, const std::wstring& t) {
            if (n <= last) return;
            if (last && n > last + 1 && (q.context.before || q.context.after || q.context.block)) block += L"  --\n";
            last = n;
            const auto it = hits.find(n);
            if (it == hits.end()) {
                block += L"  " + std::to_wstring(n) + L"- " + t + L"\n";
                return;
            }
            const LineHit& h = *it->second;
            block += L"  " + std::to_wstring(n) + L": " + h.text + L"\n";
            const std::wstring pad(std::to_wstring(n).size() + 4, L' ');
            for (const auto& [col, w] : h.more) block += pad + L"col " + std::to_wstring(col) + L": " + w + L"\n";
            if (h.beyond) block += pad + L"(" + std::to_wstring(h.beyond) + (h.beyond == 1 ? L" more match" : L" more matches") + L" in this line)\n";
        };
        for (const LineHit& h : f.lines) {
            if (index++ < offset) continue;
            if (shown >= limit) break;
            for (const auto& [n, t] : h.before) put(n, t);
            put(h.line, h.text);
            for (const auto& [n, t] : h.after) put(n, t);
            if (h.blockCut) block += L"  (the block goes on past " + std::to_wstring(kBlockMax) + L" lines)\n";
            ++shown;
        }
        if (!block.empty()) {
            std::wstring title = Relative(f.path, base);
            if (f.doc) title += InPackage(f.path) ? L"  (a text part inside the package)" : L"  (text taken from the document)";
            if (f.matches > static_cast<int>(f.lines.size())) title += L"  (" + std::to_wstring(f.matches) + L" matching lines, " + std::to_wstring(f.lines.size()) + L" shown; per_file for more)";
            body += title + L"\n" + block;
        }
        if (shown >= limit) break;
    }
    int stored = 0;
    for (const FileHits& f : r.files) stored += static_cast<int>(f.lines.size());
    if (offset + shown < stored) tail += L"More: offset=" + std::to_wstring(offset + shown) + L".\n";
    if (!isFile) head += L"Paths below " + base + L".\n";
    return {note + head + body + tail, false, false, r.timedOut};
}

// ---- recent

// rows: for a program that lists them itself (the pipe's __recent_rows): a line "#rows", how many, 1 when that is all;
// then one per line: D or F, the full path, the time in Unix seconds, and created, changed, renamed or opened.
ToolOut ToolRecent(const Json& a, bool rows = false) {
    std::wstring scope = ArgStr(a, "path");
    if (!scope.empty()) {
        scope = Normalize(Expand(scope));
        if (std::wstring code, bad = CheckFolder(scope, false, &code); !bad.empty()) return {bad, true, false, false, code};
    }
    const std::wstring query = Trim(ArgStr(a, "query"));
    const NameQuery q = ParseNameQuery(query);
    const int limit = rows ? ArgInt(a, "limit", 1000, 1, 100000) : ArgInt(a, "limit", 20, 1, 200);
    const bool walk = ArgBool(a, "walk", true);  // with path, the dates on disk too
    const int64_t span = ParseSpan(ArgStr(a, "since"), 7 * kDay), from = NowFt() - span;
    const bool system = ArgBool(a, "include_system", false);
    const std::wstring scopeKey = Key(scope);
    LoadUsage();
    // Right after the background process starts: what the last run saw is read with the index, and catching up with
    // the drives' journals only starts after that. Waiting for the second alone answered from nothing.
    WaitIndex(30000);
    WaitCatchUp(10000);
    struct Item {
        std::wstring path;
        int64_t time;
        std::wstring what;
        bool folder = false;
        const wchar_t* code = L"";  // for rows
    };
    std::unordered_map<std::wstring, Item> items;
    // Build outputs and the like: what a repository's .gitignore leaves out is churn too. Finding that out reads the
    // disk (a .git, the ignore files), so the answers are kept for a minute, for every call: a program asks again
    // and again (Slate, each time a note opens), and an edited .gitignore is seen a minute later at most.
    static std::mutex ignoreM;
    static std::unique_ptr<RepoIgnore> kept;
    static uint64_t keptAt = 0;
    std::lock_guard ignoreLock(ignoreM);
    if (!kept || GetTickCount64() - keptAt > 60000) {
        kept = std::make_unique<RepoIgnore>();
        keptAt = GetTickCount64();
    }
    RepoIgnore& ignore = *kept;
    // opened: the user opened it in Jolt, so it counts even where .gitignore leaves things out
    auto add = [&](const std::wstring& path, int64_t t, const std::wstring& what, bool folder, const wchar_t* code, bool opened = false) {
        // the cheap questions first: most paths go at one of them, and only what is left reads the disk
        if (t < from) return;
        const std::wstring k = Key(path);
        if (!scope.empty() && !IsUnder(k, scopeKey)) return;
        for (const std::wstring& p : q.pathParts)
            if (k.find(p) == std::wstring::npos) return;
        for (const std::wstring& p : q.notPaths)
            if (HasPathPart(k, p)) return;
        if (!query.empty()) {
            const std::wstring leaf = LeafOf(path);
            int sc;
            std::wstring b;
            if (!NameMatch(q, leaf.c_str(), leaf.size(), folder, sc, b)) return;
        }
        if (Private(k) || (!system && NoiseBelow(k, scopeKey))) return;
        if (!system && !opened && ignore.Check(path, false)) return;
        auto it = items.find(k);
        if (it == items.end() || it->second.time < t) items[k] = {path, t, what, folder, code};
    };
    // copied out first: the filtering reads from disk (.gitignore files), and the drive watchers need the lock
    int64_t since;
    std::vector<Act> acts;
    {
        std::lock_guard lk(g_actM);
        since = g_actSince;
        for (const auto& [k, x] : g_act)
            if (x.kind != kDeleted && x.time >= from && (scope.empty() || IsUnder(k, scopeKey))) acts.push_back(x);
    }
    for (const Act& x : acts)
        add(x.path, x.time, ActName(x.kind), false,
            x.kind == kCreated ? L"created" : x.kind == kRenamed ? L"renamed" : x.kind == kOpened ? L"opened" : L"changed", x.kind == kOpened);
    std::vector<Use> uses;
    {
        std::lock_guard lk(g_useM);
        uses = g_use;
    }
    for (const Use& u : uses) add(u.path, u.last, u.file ? L"opened in Jolt" : L"folder opened in Jolt", !u.file, L"opened", true);
    bool walked = false, walkCut = false;
    if (!scope.empty() && walk) {  // the dates on disk too: also what changed before Seek was watching
        walked = true;
        const uint64_t deadline = GetTickCount64() + 3000;
        WalkTree(scope, deadline, [&](const std::wstring& p, const WIN32_FIND_DATAW& fd) {
            const bool dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (dir)
                return !JunkDirs().count(Lower(fd.cFileName)) && !Private(Key(p)) && Key(p) != Key(DataDir()) &&  // not Seek's own files
                       (system || !ignore.Check(p, true));
            add(p, Ft(fd.ftLastWriteTime), L"modified", false, L"changed");
            return false;
        });
        walkCut = GetTickCount64() > deadline;
    }
    std::vector<Item> v;
    v.reserve(items.size());
    for (auto& [k, it] : items) v.push_back(std::move(it));
    std::sort(v.begin(), v.end(), [](const Item& x, const Item& y) { return x.time > y.time; });
    if (rows) {
        std::wstring out;
        size_t i = 0;
        int n = 0;
        for (; i < v.size() && n < limit; ++i) {
            WIN32_FILE_ATTRIBUTE_DATA d{};
            if (!FileInfo(v[i].path, d)) continue;  // gone
            const bool dir = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (dir && !v[i].folder) continue;
            out += (dir ? L"D\t" : L"F\t") + v[i].path + L"\t" + std::to_wstring((v[i].time - 116444736000000000LL) / 10000000) + L"\t" + v[i].code + L"\n";
            ++n;
        }
        const bool all = i == v.size();  // every one was looked at: the count is what is listed
        return {L"#rows\t" + std::to_wstring(all ? static_cast<size_t>(n) : v.size()) + (all && !walkCut ? L"\t1\n" : L"\t0\n") + out, false, n == 0, walkCut};
    }
    std::wstring list;
    int shown = 0;
    for (const Item& it : v) {
        if (shown >= limit) break;
        WIN32_FILE_ATTRIBUTE_DATA d{};
        if (!FileInfo(it.path, d)) continue;  // gone
        const bool dir = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (dir && !it.folder) continue;  // a folder's own date changes with what is inside: the files say more
        list += Relative(it.path, scope) + (dir ? L"\\" : L"") + L"  ·  " + it.what + L" " + Ago(it.time) +
                (dir ? L"" : L"  ·  " + SizeText((static_cast<uint64_t>(d.nFileSizeHigh) << 32) | d.nFileSizeLow)) + L"\n";
        ++shown;
    }
    std::wstring head = L"recent " + (scope.empty() ? std::wstring(L"on all drives") : L"under " + scope + L" (paths below it)") +
                        (query.empty() ? L"" : L", names like \"" + query + L"\"") + L", since " + Ago(from) + L", newest first";
    std::wstring notes = L"(Changes seen live since " + DateText(since) + L"; folders opened in Jolt";
    notes += walked ? L"; dates read from disk" + std::wstring(walkCut ? L" for part of the folder, it is big" : L"") + L")" : L")";
    // asked further back than Seek has watched, on every drive: the way to the rest said first, where it isn't missed
    const bool older = scope.empty() && from < since;
    const std::wstring before = L"Seek has watched the drives since " + DateText(since).substr(0, 10) +
                                L": for what changed before that, give a folder as path, and its dates are read from disk.\n";
    if (!shown)
        return {head + L": nothing. " + (older ? before : L"") + notes + L"\n" +
                (scope.empty() && !older ? L"Seek knows what changed while it was running, and what the drives' change journals held when it started. Pass path to read dates from disk.\n" : L""),
                false, true, walkCut};
    std::wstring tail = older ? L"(" + before.substr(0, before.size() - 1) + L")\n" : L"";
    if (v.size() > static_cast<size_t>(shown)) tail += L"(more: raise limit, narrow with query or path.)\n";
    if (!system) tail += L"System places (AppData, Windows, Program Files, temp, caches) and what .gitignore leaves out are left out; include_system shows them.\n";
    return {head + L":\n" + list + notes + L"\n" + tail, false, false, walkCut};
}

// ---- status: what the background process knows, for seek --status

std::atomic<uint64_t> g_calls{0}, g_lastCall{0};  // tool calls served, and the tick of the last one
const uint64_t g_started = GetTickCount64();

std::wstring AgoTick(uint64_t tick) { return Ago(NowFt() - static_cast<int64_t>(GetTickCount64() - tick) * 10000); }

// The index of each drive, for a program to show while the first one is made (the pipe's __status_rows): a line
// "#rows", this version and how many drives; then one per drive: its letter, loading (the background process has just
// started and is reading the indexes), indexing (the first index is being made: the names so far), ready or none,
// how many names, jolt or own (whose index it is), and when it was taken in Unix seconds (0 when there is none yet).
std::wstring StatusRows() {
    const std::vector<wchar_t> drives = FixedDrives();
    const auto vols = Volumes();
    std::wstring out = L"#rows\t" SEEK_VERSION L"\t" + std::to_wstring(drives.size()) + L"\n";
    for (const wchar_t c : drives) {
        std::shared_ptr<const Volume> v;
        for (const auto& x : vols)
            if (x->letter == c) v = x;
        std::wstring state = L"none", source = L"own";
        uint64_t names = 0;
        int64_t taken = 0;
        if (!g_indexReady) {
            state = L"loading";
        } else if (g_indexing & (1u << (c - L'A'))) {
            state = L"indexing";
            names = g_indexed[c - L'A'];
        } else if (v) {
            state = L"ready";
            names = v->count;
            taken = (v->stamp - 116444736000000000LL) / 10000000;
        }
        if (JoltHas(c)) source = L"jolt";
        out += std::wstring(1, c) + L"\t" + state + L"\t" + std::to_wstring(names) + L"\t" + source + L"\t" + std::to_wstring(std::max<int64_t>(0, taken)) + L"\n";
    }
    return out;
}

std::wstring StatusText() {
    std::wstring out = L"Seek " SEEK_VERSION L", background process " + std::to_wstring(GetCurrentProcessId()) + L", started " + AgoTick(g_started) + L", " +
                       Thousands(g_calls) + (g_calls == 1 ? L" call served" : L" calls served") + (g_calls ? L", the last " + AgoTick(g_lastCall) : L"") + L".\n";
    out += L"Its files: " + DataDir() + L"  (" + (g_rules.log ? L"log.txt has every call" : L"log off in seek.txt") + L")\nSettings: " + SettingsFile() +
           (GetFileAttributesW(SettingsFile().c_str()) == INVALID_FILE_ATTRIBUTES ? L" (none: the defaults)" : L"") + L"\n";
    out += L"Index:\n";
    const auto vols = Volumes();
    const std::vector<wchar_t> drives = FixedDrives();
    for (const wchar_t c : drives) {
        std::wstring line = L"  " + std::wstring(1, c) + L":  ";
        std::shared_ptr<const Volume> v;
        for (const auto& x : vols)
            if (x->letter == c) v = x;
        if (g_indexing & (1u << (c - L'A'))) line += L"being indexed for the first time, " + Thousands(g_indexed[c - L'A']) + L" names so far";
        else if (!v) line += L"no index";
        else line += Thousands(v->count) + L" names, " + (JoltHas(c) ? L"from Jolt's index" : L"Seek's own (walked again daily)") + L", taken " + Ago(v->stamp);
        out += line + L"\n";
    }
    {
        std::lock_guard lk(g_actM);
        out += L"Since the indexes were taken: " + Thousands(g_added.size()) + L" names created (the ones deleted again left out), " + Thousands(g_removed.size()) +
               L" deleted; past " + Thousands(kSinceMax) + L" of either, the oldest go (of the names created, what builds make first)" +
               (LetGoAll() ? L": " + LetGoText() + L" let go so far (their drives' journals are read whole at the next start)" : std::wstring()) + L". Changes remembered: " + Thousands(g_act.size()) + L", watched since " +
               DateText(g_actSince) + L", saved to activity.txt every 5 min.\n";
    }
    std::wstring caught;
    for (const wchar_t c : drives)
        if (const int64_t from = g_journalFrom[c - L'A'])
            caught += std::wstring(caught.empty() ? L"" : L", ") + c + L": " + Thousands(g_caughtUp[c - L'A']) +
                      (g_journalWhole[c - L'A'] ? L" (all of its journal, back to " + DateText(from) + L")" : L" (from where the last run left it, " + DateText(from) + L")");
    out += g_catchingUp ? L"Catching up with what was made while no background process watched, from the drives' change journals.\n"
           : caught.empty() ? L""
                            : L"Made while no background process watched, found at its start in the drives' change journals: " + caught + L".\n";
    std::wstring watching, missing, lost;
    for (const wchar_t c : drives) {
        ((g_watchAlive & (1u << (c - L'A'))) ? watching : missing) += std::wstring(1, c) + L": ";
        if (const uint32_t n = g_lostBatches[c - L'A'])
            lost += std::wstring(1, c) + L": " + std::to_wstring(n) + L", " + Thousands(g_recovered[c - L'A']) + L" names made in them found again in the journal  ";
    }
    out += L"Drive watchers: " + (watching.empty() ? L"none" : L"on " + watching) + (missing.empty() ? L"" : L"; not on " + missing + L"(tried again every 5 min)") +
           (lost.empty() ? L"" : L"; batches of changes lost (too many at once): " + lost) + L"\n";
    {
        std::lock_guard lk(g_cacheM);
        uint64_t total = 0;
        for (const auto& f : g_folders) total += f->bytes;
        out += L"Folders in memory for grep: " + std::to_wstring(g_folders.size()) + L", " + SizeText(total) + L" of " + SizeText(CacheBudget()) + L".\n";
        for (const auto& f : g_folders) {
            std::wstring line = L"  " + f->root + L"  ";
            if (!f->ready) line += L"being read";
            else {
                std::shared_lock sl(f->m, std::try_to_lock);
                line += (sl.owns_lock() ? Thousands(f->files.size()) + L" files, " : L"") + SizeText(f->bytes) + L", used " + AgoTick(f->used) +
                        (f->stale ? L", out of date: read again on the next search" : f->dirty.empty() ? L"" : L", " + Thousands(f->dirty.size()) + L" changes to apply");
            }
            out += line + L"\n";
        }
    }
    std::wstring jolt = L"not used (jolt = no in seek.txt, or SEEK_NO_JOLT)";
    if (g_rules.jolt) {
        std::lock_guard lk(g_useM);
        jolt = g_use.empty() ? L"not found; Seek keeps its own indexes"
                             : L"what it saw used ranks the results: " +
                                   Thousands(static_cast<uint64_t>(std::count_if(g_use.begin(), g_use.end(), [](const Use& u) { return !u.file; }))) + L" folders, " +
                                   Thousands(g_useFiles.size()) +
                                   L" files, and what was picked in Ctrl+P for " + Thousands(g_picks.size()) + L" texts";
    }
    return out + L"Jolt: " + jolt + L"\n";
}

// "0.4 ms", "12 ms", "1,234 ms"
std::wstring Ms(double ms) {
    if (ms < 10) {
        wchar_t b[32];
        swprintf_s(b, L"%.1f ms", ms);
        return b;
    }
    return Thousands(static_cast<uint64_t>(ms + 0.5)) + L" ms";
}

// ---- stats: what agents asked, by day and tool, kept past the log's rotation (stats.txt), for seek --stats. The
// times are counted in steps, which is enough to tell a median of 15 ms from one of 30.

constexpr double kStatBounds[] = {1, 2, 3, 5, 7, 10, 15, 20, 30, 50, 70, 100, 150, 200, 300, 500, 700, 1000, 1500, 2000, 3000, 5000, 10000};  // ms: each step's upper edge
constexpr int kStatBuckets = static_cast<int>(std::size(kStatBounds)) + 1;  // and one for what is past them
struct Stat {
    uint64_t calls = 0, errors = 0;
    int64_t nothing = 0, cut = 0;  // -1: not known (a day taken from the log, which doesn't say)
    uint64_t bucket[kStatBuckets] = {};
};
std::mutex g_statM;
std::map<std::pair<std::string, std::string>, Stat> g_stats;  // by day ("2026-11-09") and tool
bool g_statsDirty = false;

// The command line and Seek's own tests and benchmark aren't what agents asked.
bool StatCounts(const std::wstring& client) { return client != L"command line" && client != L"bench" && client.rfind(L"seek-", 0) != 0; }

void StatAdd(const std::string& day, const std::string& tool, double ms, bool error, int nothing, int cut) {
    if (tool != "find" && tool != "grep" && tool != "recent") return;
    std::lock_guard lk(g_statM);
    Stat& s = g_stats[{day, tool}];
    ++s.calls;
    s.errors += error;
    if (nothing < 0 || s.nothing < 0) {
        s.nothing = s.cut = -1;
    } else {
        s.nothing += nothing;
        s.cut += cut;
    }
    int b = 0;
    while (b < kStatBuckets - 1 && ms > kStatBounds[b]) ++b;
    ++s.bucket[b];
    g_statsDirty = true;
}

std::wstring StatsFile() { return DataDir() + L"\\stats.txt"; }

void StatsSave() {
    std::string out = "# Seek: what agents asked, by day and tool: calls, errors, found nothing, cut by the time budget (-1: not known), and how\n"
                      "# many took up to 1, 2, 3, 5, 7, 10, 15, 20, 30, 50, 70, 100, 150, 200, 300, 500, 700, 1000, 1500, 2000, 3000, 5000, 10000 ms,\n"
                      "# and more. Rewritten automatically; seek --stats shows it.\n";
    {
        std::lock_guard lk(g_statM);
        if (!g_statsDirty) return;
        g_statsDirty = false;
        for (const auto& [k, s] : g_stats) {
            out += k.first + "\t" + k.second + "\t" + std::to_string(s.calls) + "\t" + std::to_string(s.errors) + "\t" + std::to_string(s.nothing) + "\t" +
                   std::to_string(s.cut) + "\t";
            for (int b = 0; b < kStatBuckets; ++b) out += (b ? " " : "") + std::to_string(s.bucket[b]);
            out += "\n";
        }
    }
    const std::wstring f = StatsFile(), tmp = f + L".tmp";
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        o << out;
    }
    MoveFileExW(tmp.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING);
}

// From stats.txt. The first time there is none: then from what the log still has, which doesn't say what found
// nothing or was cut.
void StatsLoad() {
    std::ifstream in(StatsFile(), std::ios::binary);
    std::string line;
    if (in) {
        std::lock_guard lk(g_statM);
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            const std::vector<std::string> f = Fields(line);
            if (f.size() < 7) continue;
            Stat s;
            s.calls = _strtoui64(f[2].c_str(), nullptr, 10);
            s.errors = _strtoui64(f[3].c_str(), nullptr, 10);
            s.nothing = _strtoi64(f[4].c_str(), nullptr, 10);
            s.cut = _strtoi64(f[5].c_str(), nullptr, 10);
            const char* p = f[6].c_str();
            for (int b = 0; b < kStatBuckets && *p; ++b) {
                char* end = nullptr;
                s.bucket[b] = _strtoui64(p, &end, 10);
                p = end;
            }
            g_stats[{f[0], f[1]}] = s;
        }
        return;
    }
    for (const wchar_t* name : {L"\\log.old.txt", L"\\log.txt"}) {
        std::ifstream log(DataDir() + name, std::ios::binary);
        while (std::getline(log, line)) {  // "2026-11-08 18:32  client  find {...}  ->  ok, 12 ms"
            const size_t arrow = line.rfind("  ->  ");
            if (line.size() < 20 || arrow == std::string::npos) continue;
            size_t at = std::string::npos;
            std::string tool;
            for (const char* t : {"find", "grep", "recent"})
                if (const size_t p = line.find(std::string("  ") + t + " {", 16); p < at) {
                    at = p;
                    tool = t;
                }
            if (at == std::string::npos || at < 18 || !StatCounts(Wide(line.substr(18, at - 18)))) continue;
            const std::string res = line.substr(arrow + 6);  // "ok, 1,234 ms"
            const size_t comma = res.find(", ");
            if (comma == std::string::npos) continue;
            std::string num;
            for (const char c : res.substr(comma + 2)) {
                if (isdigit(static_cast<unsigned char>(c)) || c == '.') num += c;
                else if (c != ',') break;
            }
            StatAdd(line.substr(0, 10), tool, atof(num.c_str()), res.rfind("error", 0) == 0, -1, -1);
        }
    }
}

// The last `days` days with calls, a row per tool, and their total.
std::wstring StatsText(int days) {
    std::lock_guard lk(g_statM);
    if (g_stats.empty()) return L"Seek " SEEK_VERSION L": no calls from agents counted yet. (" + StatsFile() + L")\n";
    std::vector<std::string> shown;  // the days, the newest first
    for (auto it = g_stats.rbegin(); it != g_stats.rend(); ++it)
        if (shown.empty() || shown.back() != it->first.first) {
            if (static_cast<int>(shown.size()) == days) break;
            shown.push_back(it->first.first);
        }
    auto cell = [](const std::wstring& s, size_t w) { return std::wstring(w > s.size() ? w - s.size() : 0, L' ') + s; };
    auto within = [](const Stat& s, double share) -> std::wstring {  // the step that share of the calls fit in
        const uint64_t need = std::max<uint64_t>(1, static_cast<uint64_t>(std::ceil(static_cast<double>(s.calls) * share)));
        uint64_t seen = 0;
        for (int b = 0; b < kStatBuckets; ++b)
            if ((seen += s.bucket[b]) >= need) return b < kStatBuckets - 1 ? Thousands(static_cast<uint64_t>(kStatBounds[b])) : L">10,000";
        return L"?";
    };
    auto row = [&](const std::wstring& day, const std::string& tool, const Stat& s) {
        return day + std::wstring(12 - day.size(), L' ') + Wide(tool) + std::wstring(8 - tool.size(), L' ') + cell(Thousands(s.calls), 6) + cell(within(s, 0.5), 8) +
               cell(within(s, 0.95), 8) + cell(s.nothing < 0 ? L"-" : Thousands(static_cast<uint64_t>(s.nothing)), 9) +
               cell(s.cut < 0 ? L"-" : Thousands(static_cast<uint64_t>(s.cut)), 6) + cell(Thousands(s.errors), 8) + L"\n";
    };
    std::wstring out = L"Seek " SEEK_VERSION L": what agents asked, the last " + std::to_wstring(shown.size()) + (shown.size() == 1 ? L" day" : L" days") +
                       L" with calls. Times are the tool's own, in ms: half of the calls took at most `median`, 95 of 100 at most `p95`.\n" +
                       L"day         tool     calls  median     p95  nothing   cut  errors\n";
    std::map<std::string, Stat> total;
    for (const std::string& day : shown) {
        bool first = true;
        for (const char* tool : {"find", "grep", "recent"}) {
            const auto it = g_stats.find({day, tool});
            if (it == g_stats.end()) continue;
            out += row(first ? Wide(day) : L"", tool, it->second);
            first = false;
            Stat& t = total[tool];
            t.calls += it->second.calls;
            t.errors += it->second.errors;
            if (it->second.nothing < 0 || t.nothing < 0) t.nothing = t.cut = -1;
            else t.nothing += it->second.nothing, t.cut += it->second.cut;
            for (int b = 0; b < kStatBuckets; ++b) t.bucket[b] += it->second.bucket[b];
        }
    }
    if (shown.size() > 1) {
        bool first = true;
        for (const char* tool : {"find", "grep", "recent"})
            if (const auto it = total.find(tool); it != total.end()) {
                out += row(first ? L"all of them" : L"", tool, it->second);
                first = false;
            }
    }
    return out + L"nothing: found nothing. cut: stopped at the time budget, with part of the answer. -: not known, for days taken from the log.\n"
                 L"The command line and Seek's own tests and benchmark aren't counted. Kept in " + StatsFile() + L"\n";
}

ToolOut RunTool(const std::string& name, const Json& args, const std::wstring& client) {
    const auto t0 = std::chrono::steady_clock::now();
    ++g_calls;
    g_lastCall = GetTickCount64();
    ToolOut out;
    try {
        if (name == "find") out = ToolFind(args);
        else if (name == "grep") out = ToolGrep(args);
        else if (name == "recent") out = ToolRecent(args);
        else out = {L"Unknown tool: " + Wide(name) + L". The tools are find, grep and recent.", true, false, false, L"unknown_command"};
    } catch (const std::exception& e) {
        out = {L"Seek failed: " + Wide(e.what()), true};
    }
    std::string argText;
    JsonWrite(args, argText);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    Audit((client.empty() ? L"?" : client) + L"  " + Wide(name) + L" " + Wide(argText) + L"  ->  " + (out.error ? L"error" : L"ok") + L", " + Ms(ms));
    if (g_watching && StatCounts(client)) StatAdd(Utf8(DateText(NowFt()).substr(0, 10)), name, ms, out.error, out.nothing, out.cut);  // in the background process
    return out;
}
