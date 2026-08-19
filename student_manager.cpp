#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <optional>

using namespace std;

static const string DATA_FILE = "student_records.txt";

struct Mark {
    bool known = false;
    double pct = 0.0;
    int year = 0;
};

struct Student {
    int id;
    string name;
    string batch;
    string status;
    string stream;
    string address;
    string mobile;
    Mark tenth, eleventh, twelfth;
};

// ---------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------
string jsonEscape(const string &s) {
    string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': break;
            case '\t': out += "\\t"; break;
            default: out += c;
        }
    }
    return out;
}

// Strip '|' so it can never break our line format if a teacher happens
// to type one into a name/address field.
string sanitizePipe(string s) {
    replace(s.begin(), s.end(), '|', ' ');
    return s;
}

vector<string> splitPipe(const string &line) {
    vector<string> fields;
    stringstream ss(line);
    string item;
    while (getline(ss, item, '|')) fields.push_back(item);
    return fields;
}

Mark parseMark(const string &pctStr, const string &yearStr) {
    Mark m;
    if (pctStr == "NA" || yearStr == "NA" || pctStr.empty()) {
        m.known = false;
        return m;
    }
    try {
        m.pct = stod(pctStr);
        m.year = yearStr.empty() ? 0 : stoi(yearStr);
        m.known = true;
    } catch (...) {
        m.known = false;
    }
    return m;
}

string markJson(const Mark &m) {
    ostringstream o;
    if (!m.known) {
        o << "{\"percentage\":null,\"year\":null}";
    } else {
        o << "{\"percentage\":" << fixed << setprecision(2) << m.pct
          << ",\"year\":" << m.year << "}";
    }
    return o.str();
}

string studentJson(const Student &s) {
    ostringstream o;
    o << "{"
      << "\"id\":" << s.id << ","
      << "\"name\":\"" << jsonEscape(s.name) << "\","
      << "\"batch\":\"" << jsonEscape(s.batch) << "\","
      << "\"status\":\"" << jsonEscape(s.status) << "\","
      << "\"stream\":\"" << jsonEscape(s.stream) << "\","
      << "\"address\":\"" << jsonEscape(s.address) << "\","
      << "\"mobile\":\"" << jsonEscape(s.mobile) << "\","
      << "\"tenth\":" << markJson(s.tenth) << ","
      << "\"eleventh\":" << markJson(s.eleventh) << ","
      << "\"twelfth\":" << markJson(s.twelfth)
      << "}";
    return o.str();
}

// ---------------------------------------------------------------------
// File I/O — whole-file load/save, same pattern as the original
// StudentList class, extended so update/delete are just "load, modify
// the vector, save" instead of only ever appending.
// ---------------------------------------------------------------------
vector<Student> loadAll() {
    vector<Student> students;
    ifstream in(DATA_FILE);
    if (!in.is_open()) return students;

    string line;
    while (getline(in, line)) {
        if (line.empty()) continue; // tolerate stray blank lines
        Student s;
        s.id = stoi(line);
        getline(in, s.name);
        getline(in, s.batch);
        getline(in, s.status);
        getline(in, s.stream);
        getline(in, s.address);
        getline(in, s.mobile);

        string tenthLine, eleventhLine, twelfthLine;
        getline(in, tenthLine);
        getline(in, eleventhLine);
        getline(in, twelfthLine);

        auto parseLine = [](const string &l) -> Mark {
            stringstream ss(l);
            string pctStr, yearStr;
            ss >> pctStr >> yearStr;
            return parseMark(pctStr, yearStr);
        };
        s.tenth = parseLine(tenthLine);
        s.eleventh = parseLine(eleventhLine);
        s.twelfth = parseLine(twelfthLine);

        students.push_back(s);
    }
    return students;
}

void saveAll(const vector<Student> &students) {
    ofstream out(DATA_FILE, ios::trunc);
    auto markLine = [](const Mark &m) -> string {
        if (!m.known) return "NA NA";
        ostringstream o;
        o << fixed << setprecision(2) << m.pct << " " << m.year;
        return o.str();
    };
    for (const auto &s : students) {
        out << s.id << "\n"
            << s.name << "\n"
            << s.batch << "\n"
            << s.status << "\n"
            << s.stream << "\n"
            << s.address << "\n"
            << s.mobile << "\n"
            << markLine(s.tenth) << "\n"
            << markLine(s.eleventh) << "\n"
            << markLine(s.twelfth) << "\n";
    }
}

int nextId(const vector<Student> &students) {
    int mx = 0;
    for (const auto &s : students) mx = max(mx, s.id);
    return mx + 1;
}

// Builds a Student from a 12-field pipe-delimited line (id is assigned
// by the caller, not read from input).
bool studentFromFields(const vector<string> &f, Student &out, string &err) {
    if (f.size() < 12) { err = "Expected 12 fields, got " + to_string(f.size()); return false; }
    out.name = sanitizePipe(f[0]);
    out.batch = sanitizePipe(f[1]);
    out.status = sanitizePipe(f[2]);
    out.stream = sanitizePipe(f[3]);
    out.address = sanitizePipe(f[4]);
    out.mobile = sanitizePipe(f[5]);
    if (out.name.empty()) { err = "Name is required"; return false; }
    out.tenth = parseMark(f[6], f[7]);
    out.eleventh = parseMark(f[8], f[9]);
    out.twelfth = parseMark(f[10], f[11]);
    return true;
}

// ---------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------
void cmdList() {
    auto students = loadAll();
    cout << "[";
    for (size_t i = 0; i < students.size(); i++) {
        if (i) cout << ",";
        cout << studentJson(students[i]);
    }
    cout << "]" << endl;
}

int cmdAdd() {
    string line;
    getline(cin, line);
    auto fields = splitPipe(line);

    Student s;
    string err;
    if (!studentFromFields(fields, s, err)) {
        cout << "{\"success\":false,\"message\":\"" << jsonEscape(err) << "\"}" << endl;
        return 1;
    }

    auto students = loadAll();
    s.id = nextId(students);
    students.push_back(s);
    saveAll(students);

    cout << "{\"success\":true,\"student\":" << studentJson(s) << "}" << endl;
    return 0;
}

int cmdUpdate(int id) {
    string line;
    getline(cin, line);
    auto fields = splitPipe(line);

    Student updated;
    string err;
    if (!studentFromFields(fields, updated, err)) {
        cout << "{\"success\":false,\"message\":\"" << jsonEscape(err) << "\"}" << endl;
        return 1;
    }

    auto students = loadAll();
    bool found = false;
    for (auto &s : students) {
        if (s.id == id) {
            updated.id = id;
            s = updated;
            found = true;
            break;
        }
    }
    if (!found) {
        cout << "{\"success\":false,\"message\":\"Student not found\"}" << endl;
        return 1;
    }
    saveAll(students);
    cout << "{\"success\":true,\"student\":" << studentJson(updated) << "}" << endl;
    return 0;
}

int cmdDelete(int id) {
    auto students = loadAll();
    size_t before = students.size();
    students.erase(remove_if(students.begin(), students.end(),
                              [&](const Student &s) { return s.id == id; }),
                   students.end());
    if (students.size() == before) {
        cout << "{\"success\":false,\"message\":\"Student not found\"}" << endl;
        return 1;
    }
    saveAll(students);
    cout << "{\"success\":true}" << endl;
    return 0;
}

// Creates a starter file with a few students spanning different batches,
// only if the data file doesn't already exist.
void cmdSeed() {
    ifstream check(DATA_FILE);
    if (check.good()) {
        cout << "{\"success\":true,\"message\":\"Data file already exists, left untouched\"}" << endl;
        return;
    }
    vector<Student> students;
    {
        Student s; s.id = 1; s.name = "Aarav Sharma"; s.batch = "2022-2025"; s.status = "Graduated";
        s.stream = "Science"; s.address = "12 MG Road, Chennai"; s.mobile = "9876543210";
        s.tenth = {true, 91.2, 2020}; s.eleventh = {true, 88.5, 2021}; s.twelfth = {true, 93.4, 2022};
        students.push_back(s);
    }
    {
        Student s; s.id = 2; s.name = "Diya Patel"; s.batch = "2023-2026"; s.status = "Studying";
        s.stream = "Commerce"; s.address = "45 Anna Nagar, Chennai"; s.mobile = "9876501234";
        s.tenth = {true, 85.0, 2021}; s.eleventh = {true, 82.3, 2022}; s.twelfth = {false, 0, 0};
        students.push_back(s);
    }
    {
        Student s; s.id = 3; s.name = "Kabir Khan"; s.batch = "2020-2023"; s.status = "Graduated";
        s.stream = "Arts"; s.address = "9 T Nagar, Chennai"; s.mobile = "9123456780";
        s.tenth = {true, 78.6, 2018}; s.eleventh = {true, 80.1, 2019}; s.twelfth = {true, 84.0, 2020};
        students.push_back(s);
    }
    saveAll(students);
    cout << "{\"success\":true,\"message\":\"Seed data written\"}" << endl;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        cerr << "Usage: student_manager <list|add|update|delete|seed> [id]" << endl;
        return 1;
    }
    string cmd = argv[1];

    if (cmd == "list") { cmdList(); return 0; }
    if (cmd == "seed") { cmdSeed(); return 0; }
    if (cmd == "add") { return cmdAdd(); }
    if (cmd == "update") {
        if (argc < 3) { cerr << "update requires an id" << endl; return 1; }
        return cmdUpdate(stoi(argv[2]));
    }
    if (cmd == "delete") {
        if (argc < 3) { cerr << "delete requires an id" << endl; return 1; }
        return cmdDelete(stoi(argv[2]));
    }

    cerr << "Unknown command: " << cmd << endl;
    return 1;
}
