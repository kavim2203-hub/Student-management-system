#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <vector>
#include <cstdlib>
#include <algorithm>
#include <stdexcept>

using namespace std;

// Person remains the base class. Student inherits identity from Person.
class Person {
protected:
    string name;
    int id;

public:
    Person() : name("Unknown"), id(0) {}
    Person(const string& n, int i) : name(n), id(i) {}

    virtual ~Person() = default;

    virtual void displayInfo() const {
        cout << "Name: " << name << "\nID: " << id;
    }

    int getID() const { return id; }
    string getName() const { return name; }
};

class Student : public Person {
private:
    static const int MAX_GRADES = 10;

    // Original project fields retained.
    int grades[MAX_GRADES]{};
    int gradeCount;
    double average;
    string address;
    string mobileNumber;
    string className;

    // Fields required by the website.
    string batch;
    string status;
    string stream;
    double tenthPercentage;
    int tenthYear;
    double eleventhPercentage;
    int eleventhYear;
    double twelfthPercentage;
    int twelfthYear;

public:
    Student()
        : Person(), gradeCount(0), average(0.0),
          tenthPercentage(-1), tenthYear(0),
          eleventhPercentage(-1), eleventhYear(0),
          twelfthPercentage(-1), twelfthYear(0) {}

    // Original constructor retained for the console application.
    Student(string n, int i, string addr, string mobile, string cls)
        : Person(n, i), gradeCount(0), average(0.0),
          address(addr), mobileNumber(mobile), className(cls),
          batch(cls), status("Studying"), stream(""),
          tenthPercentage(-1), tenthYear(0),
          eleventhPercentage(-1), eleventhYear(0),
          twelfthPercentage(-1), twelfthYear(0) {}

    // Constructor used by the web API.
    Student(int studentId, const string& n, const string& studentBatch,
            const string& studentStatus, const string& studentStream,
            const string& addr, const string& mobile,
            double tenthPct, int tenthPassYear,
            double eleventhPct, int eleventhPassYear,
            double twelfthPct, int twelfthPassYear)
        : Person(n, studentId), gradeCount(0), average(0.0),
          address(addr), mobileNumber(mobile), className(studentBatch),
          batch(studentBatch), status(studentStatus), stream(studentStream),
          tenthPercentage(tenthPct), tenthYear(tenthPassYear),
          eleventhPercentage(eleventhPct), eleventhYear(eleventhPassYear),
          twelfthPercentage(twelfthPct), twelfthYear(twelfthPassYear) {}

    bool addGrade(int grade) {
        if (gradeCount >= MAX_GRADES) return false;
        grades[gradeCount++] = grade;
        return true;
    }

    void calculateAverage() {
        if (gradeCount == 0) {
            average = 0.0;
            return;
        }
        int sum = 0;
        for (int i = 0; i < gradeCount; ++i) sum += grades[i];
        average = static_cast<double>(sum) / gradeCount;
    }

    void displayInfo() const override {
        Person::displayInfo();
        cout << "\nClass: " << className
             << "\nGrades: ";
        for (int i = 0; i < gradeCount; ++i) cout << grades[i] << " ";
        cout << "\nAverage: " << average
             << "\nAddress: " << address
             << "\nMobile: " << mobileNumber
             << "\nBatch: " << batch
             << "\nStatus: " << status
             << "\nStream: " << stream << "\n";
    }

    string getAddress() const { return address; }
    string getMobileNumber() const { return mobileNumber; }
    string getClassName() const { return className; }
    int getGradeCount() const { return gradeCount; }
    void copyGradesFrom(const Student& other) {
        gradeCount = other.gradeCount;
        for (int i = 0; i < gradeCount; ++i) grades[i] = other.grades[i];
        average = other.average;
    }
    void loadGrades(const vector<int>& savedGrades) {
        gradeCount = 0;
        for (int grade : savedGrades) {
            if (gradeCount < MAX_GRADES) grades[gradeCount++] = grade;
        }
        calculateAverage();
    }
    int getGrade(int index) const {
        if (index < 0 || index >= gradeCount) throw out_of_range("Invalid grade index");
        return grades[index];
    }
    double getAverage() const { return average; }
    static int getMaxGrade() { return MAX_GRADES; }

    string getBatch() const { return batch; }
    string getStatus() const { return status; }
    string getStream() const { return stream; }
    double getTenthPercentage() const { return tenthPercentage; }
    int getTenthYear() const { return tenthYear; }
    double getEleventhPercentage() const { return eleventhPercentage; }
    int getEleventhYear() const { return eleventhYear; }
    double getTwelfthPercentage() const { return twelfthPercentage; }
    int getTwelfthYear() const { return twelfthYear; }
};

// Original doubly linked-list node structure retained.
struct node {
    Student student;
    node* next;
    node* prev;

    explicit node(const Student& s) : student(s), next(nullptr), prev(nullptr) {}
};

class StudentList {
private:
    node* head;
    node* tail;
    int size;

    static string cleanField(string value) {
        for (char& ch : value) {
            if (ch == '|' || ch == '\n' || ch == '\r') ch = ' ';
        }
        return value;
    }

    static vector<string> splitPipe(const string& line) {
        vector<string> fields;
        string field;
        stringstream ss(line);
        while (getline(ss, field, '|')) fields.push_back(field);
        if (!line.empty() && line.back() == '|') fields.push_back("");
        return fields;
    }

    static string numberOrNA(double value) {
        if (value < 0) return "NA";
        ostringstream out;
        out << setprecision(10) << value;
        return out.str();
    }

    static string yearOrNA(int year) {
        return year <= 0 ? "NA" : to_string(year);
    }

    static double parsePercentage(const string& value) {
        if (value.empty() || value == "NA") return -1;
        size_t used = 0;
        double parsed = stod(value, &used);
        if (used != value.size() || parsed < 0 || parsed > 100)
            throw runtime_error("Percentage must be between 0 and 100.");
        return parsed;
    }

    static int parseYear(const string& value) {
        if (value.empty() || value == "NA") return 0;
        size_t used = 0;
        int parsed = stoi(value, &used);
        if (used != value.size() || parsed < 1900 || parsed > 2200)
            throw runtime_error("Passing year is invalid.");
        return parsed;
    }

    static string jsonEscape(const string& value) {
        ostringstream out;
        for (unsigned char ch : value) {
            switch (ch) {
                case '"': out << "\\\""; break;
                case '\\': out << "\\\\"; break;
                case '\b': out << "\\b"; break;
                case '\f': out << "\\f"; break;
                case '\n': out << "\\n"; break;
                case '\r': out << "\\r"; break;
                case '\t': out << "\\t"; break;
                default:
                    if (ch < 0x20) {
                        out << "\\u" << hex << setw(4) << setfill('0') << static_cast<int>(ch) << dec;
                    } else out << ch;
            }
        }
        return out.str();
    }

    static void printNullableNumber(double value) {
        if (value < 0) cout << "null";
        else cout << setprecision(10) << value;
    }

    static void printNullableYear(int year) {
        if (year <= 0) cout << "null";
        else cout << year;
    }

    static void printStudentJSON(const Student& s) {
        cout << "{\"id\":" << s.getID()
             << ",\"name\":\"" << jsonEscape(s.getName())
             << "\",\"batch\":\"" << jsonEscape(s.getBatch())
             << "\",\"status\":\"" << jsonEscape(s.getStatus())
             << "\",\"stream\":\"" << jsonEscape(s.getStream())
             << "\",\"address\":\"" << jsonEscape(s.getAddress())
             << "\",\"mobile\":\"" << jsonEscape(s.getMobileNumber()) << "\""
             << ",\"tenth\":{\"percentage\":";
        printNullableNumber(s.getTenthPercentage());
        cout << ",\"year\":";
        printNullableYear(s.getTenthYear());
        cout << "},\"eleventh\":{\"percentage\":";
        printNullableNumber(s.getEleventhPercentage());
        cout << ",\"year\":";
        printNullableYear(s.getEleventhYear());
        cout << "},\"twelfth\":{\"percentage\":";
        printNullableNumber(s.getTwelfthPercentage());
        cout << ",\"year\":";
        printNullableYear(s.getTwelfthYear());
        cout << "},\"grades\":[";
        for (int i = 0; i < s.getGradeCount(); ++i) {
            if (i) cout << ",";
            cout << s.getGrade(i);
        }
        cout << "],\"average\":" << s.getAverage() << "}";
    }

    string dataFilePath() const {
        const char* configured = getenv("STUDENT_DATA_FILE");
        return (configured && *configured) ? configured : "student_records.txt";
    }

    void clear() {
        node* current = head;
        while (current) {
            node* nextNode = current->next;
            delete current;
            current = nextNode;
        }
        head = tail = nullptr;
        size = 0;
    }

public:
    StudentList() : head(nullptr), tail(nullptr), size(0) {}
    StudentList(const StudentList&) = delete;
    StudentList& operator=(const StudentList&) = delete;

    ~StudentList() { clear(); }

    bool isEmpty() const { return head == nullptr; }
    int getSize() const { return size; }

    node* gethead() const { return head; }

    Student* findByID(int studentId) {
        for (node* current = head; current; current = current->next) {
            if (current->student.getID() == studentId) return &current->student;
        }
        return nullptr;
    }

    const Student* findByID(int studentId) const {
        for (node* current = head; current; current = current->next) {
            if (current->student.getID() == studentId) return &current->student;
        }
        return nullptr;
    }

    int nextID() const {
        int highest = 0;
        for (node* current = head; current; current = current->next)
            highest = max(highest, current->student.getID());
        return highest + 1;
    }

    bool addStudent(const Student& student) {
        if (findByID(student.getID())) return false;
        node* newNode = new node(student);
        newNode->prev = tail;
        if (!head) head = tail = newNode;
        else {
            tail->next = newNode;
            tail = newNode;
        }
        ++size;
        return true;
    }

    bool updateStudent(int studentId, const Student& updated) {
        Student* existing = findByID(studentId);
        if (!existing) return false;
        vector<int> preservedGrades;
        for (int i = 0; i < existing->getGradeCount(); ++i) preservedGrades.push_back(existing->getGrade(i));
        *existing = updated;
        existing->loadGrades(preservedGrades);
        return true;
    }

    bool deleteStudent(int studentId) {
        node* current = head;
        while (current && current->student.getID() != studentId)
            current = current->next;
        if (!current) return false;

        if (current->prev) current->prev->next = current->next;
        else head = current->next;

        if (current->next) current->next->prev = current->prev;
        else tail = current->prev;

        delete current;
        --size;
        return true;
    }

    void displayStudents() const {
        if (isEmpty()) {
            cout << "No student records found.\n";
            return;
        }
        for (node* current = head; current; current = current->next) {
            current->student.displayInfo();
            cout << "-----------------\n";
        }
    }

    bool load() {
        clear();
        ifstream input(dataFilePath());
        if (!input.is_open()) return true; // New installation: no file yet.

        string header;
        if (!getline(input, header)) return true;
        if (header != "SMS_WEB_V1") {
            throw runtime_error(
                "Existing student_records.txt uses the old format. Back it up and migrate it before using the web API."
            );
        }

        string line;
        while (getline(input, line)) {
            if (line.empty()) continue;
            vector<string> f = splitPipe(line);
            if (f.size() != 15)
                throw runtime_error("Invalid student record in student_records.txt.");

            int studentId = stoi(f[0]);
            Student s(studentId, f[1], f[2], f[3], f[4], f[5], f[6],
                      parsePercentage(f[7]), parseYear(f[8]),
                      parsePercentage(f[9]), parseYear(f[10]),
                      parsePercentage(f[11]), parseYear(f[12]));
            vector<int> savedGrades;
            if (!f[13].empty()) {
                stringstream gradeStream(f[13]);
                string gradeValue;
                while (getline(gradeStream, gradeValue, ',')) {
                    if (!gradeValue.empty()) savedGrades.push_back(stoi(gradeValue));
                }
            }
            s.loadGrades(savedGrades);
            if (!addStudent(s))
                throw runtime_error("Duplicate student ID in student_records.txt.");
        }
        return true;
    }

    bool save() const {
        const string path = dataFilePath();
        const string tempPath = path + ".tmp";
        ofstream output(tempPath, ios::trunc);
        if (!output.is_open()) throw runtime_error("Cannot open student data file for writing.");

        output << "SMS_WEB_V1\n";
        for (node* current = head; current; current = current->next) {
            const Student& s = current->student;
            output << s.getID() << '|'
                   << cleanField(s.getName()) << '|'
                   << cleanField(s.getBatch()) << '|'
                   << cleanField(s.getStatus()) << '|'
                   << cleanField(s.getStream()) << '|'
                   << cleanField(s.getAddress()) << '|'
                   << cleanField(s.getMobileNumber()) << '|'
                   << numberOrNA(s.getTenthPercentage()) << '|'
                   << yearOrNA(s.getTenthYear()) << '|'
                   << numberOrNA(s.getEleventhPercentage()) << '|'
                   << yearOrNA(s.getEleventhYear()) << '|'
                   << numberOrNA(s.getTwelfthPercentage()) << '|'
                   << yearOrNA(s.getTwelfthYear()) << '|';
            for (int i = 0; i < s.getGradeCount(); ++i) {
                if (i) output << ',';
                output << s.getGrade(i);
            }
            output << '|' << setprecision(10) << s.getAverage() << '\n';
        }
        output.close();
        if (!output) throw runtime_error("Failed while writing student data.");

        // Replace the old file only after the temporary file is complete.
        if (remove(path.c_str()) != 0 && ifstream(path).good()) {
            remove(tempPath.c_str());
            throw runtime_error("Could not replace the existing student data file.");
        }
        if (rename(tempPath.c_str(), path.c_str()) != 0) {
            remove(tempPath.c_str());
            throw runtime_error("Could not finalize the student data file.");
        }
        return true;
    }

    void listJSON() const {
        cout << "[";
        bool first = true;
        for (node* current = head; current; current = current->next) {
            if (!first) cout << ",";
            printStudentJSON(current->student);
            first = false;
        }
        cout << "]\n";
    }

    static Student studentFromPipeInput(const string& input, int id) {
        vector<string> f = splitPipe(input);
        if (f.size() != 12)
            throw runtime_error("Expected 12 pipe-separated fields.");

        if (f[0].empty()) throw runtime_error("Name is required.");
        if (f[1].empty()) throw runtime_error("Batch is required.");
        if (f[2] != "Studying" && f[2] != "Graduated")
            throw runtime_error("Status must be Studying or Graduated.");

        return Student(id, f[0], f[1], f[2], f[3], f[4], f[5],
                       parsePercentage(f[6]), parseYear(f[7]),
                       parsePercentage(f[8]), parseYear(f[9]),
                       parsePercentage(f[10]), parseYear(f[11]));
    }
};

static void printErrorJSON(const string& message) {
    cout << "{\"success\":false,\"message\":\"";
    for (char ch : message) {
        if (ch == '"' || ch == '\\') cout << '\\';
        if (ch == '\n' || ch == '\r') cout << ' ';
        else cout << ch;
    }
    cout << "\"}\n";
}

static int runCommand(int argc, char* argv[]) {
    const string command = argv[1];
    try {
        StudentList students;
        students.load();

        if (command == "seed") {
            students.save();
            cout << "{\"success\":true,\"message\":\"Storage initialized.\"}\n";
            return 0;
        }

        if (command == "list") {
            students.listJSON();
            return 0;
        }

        if (command == "add") {
            string input;
            if (!getline(cin, input)) throw runtime_error("No student data received.");
            Student student = StudentList::studentFromPipeInput(input, students.nextID());
            students.addStudent(student);
            students.save();
            cout << "{\"success\":true,\"id\":" << student.getID() << "}\n";
            return 0;
        }

        if (command == "update") {
            if (argc < 3) throw runtime_error("Student ID is required for update.");
            int id = stoi(argv[2]);
            string input;
            if (!getline(cin, input)) throw runtime_error("No student data received.");
            Student updated = StudentList::studentFromPipeInput(input, id);
            if (!students.updateStudent(id, updated))
                throw runtime_error("Student not found.");
            students.save();
            cout << "{\"success\":true,\"id\":" << id << "}\n";
            return 0;
        }

        if (command == "delete") {
            if (argc < 3) throw runtime_error("Student ID is required for delete.");
            int id = stoi(argv[2]);
            if (!students.deleteStudent(id)) throw runtime_error("Student not found.");
            students.save();
            cout << "{\"success\":true,\"id\":" << id << "}\n";
            return 0;
        }

        throw runtime_error("Unknown command: " + command);
    } catch (const exception& ex) {
        printErrorJSON(ex.what());
        return 1;
    }
}

static void runInteractiveMenu() {
    StudentList studentList;
    try {
        studentList.load();
    } catch (const exception& ex) {
        cerr << "Storage error: " << ex.what() << "\n";
        return;
    }

    int choice = 0;
    do {
        cout << "\nSTUDENT MENU\n"
             << "1. Add Student\n"
             << "2. Display Students\n"
             << "3. Exit\n"
             << "Choice: ";

        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(10000, '\n');
            cout << "Invalid input.\n";
            continue;
        }

        if (choice == 1) {
            string name, address, mobile, className;
            int grade, studentId;
            cin.ignore(10000, '\n');

            cout << "Name: ";
            getline(cin, name);
            cout << "ID: ";
            if (!(cin >> studentId)) { cin.clear(); cin.ignore(10000, '\n'); cout << "Invalid ID.\n"; continue; }
            cin.ignore(10000, '\n');
            cout << "Address: ";
            getline(cin, address);
            cout << "Mobile: ";
            getline(cin, mobile);
            cout << "Class: ";
            getline(cin, className);

            Student student(name, studentId, address, mobile, className);
            cout << "Enter test (-1 to stop):\n";
            for (int i = 0; i < Student::getMaxGrade(); ++i) {
                cout << "Test " << (i + 1) << ": ";
                if (!(cin >> grade)) {
                    cin.clear();
                    cin.ignore(10000, '\n');
                    cout << "Invalid grade input.\n";
                    break;
                }
                if (grade == -1) break;
                if (!student.addGrade(grade)) break;
            }
            student.calculateAverage();
            if (!studentList.addStudent(student)) { cout << "A student with this ID already exists.\n"; continue; }
            try { studentList.save(); }
            catch (const exception& ex) { cerr << ex.what() << "\n"; }
        } else if (choice == 2) {
            studentList.displayStudents();
        } else if (choice == 3) {
            cout << "Exiting...\n";
        } else {
            cout << "Invalid choice.\n";
        }
    } while (choice != 3);
}

int main(int argc, char* argv[]) {
    if (argc > 1) return runCommand(argc, argv);
    runInteractiveMenu();
    return 0;
}
