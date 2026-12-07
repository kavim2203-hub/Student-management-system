#include <iostream>
#include <string>
#include <fstream>
using namespace std;
class Person
{
protected:
    string name;
    int id;
public:
    Person() : name("Unknown"), id(0) {}
    Person(string n, int i) : name(n), id(i) {}
    void displayInfo()
    {
        cout << "Name: " << name << "\nID: " << id;
    }
    int getID() const { return id; }
    string getName() const { return name; }
};

class Student : public Person
{
private:
    static const int MAX_GRADES = 10;
    int grades[MAX_GRADES];
    int gradeCount;
    double average;
    string address;
    string mobileNumber;
    string className;

public:
    Student() : Person(), gradeCount(0), average(0.0) {}
    Student(string n, int i, string addr, string mobile, string cls)
        : Person(n, i), address(addr), mobileNumber(mobile), className(cls), gradeCount(0), average(0.0) {}

    void addGrade(int grade)
    {
        if (gradeCount < MAX_GRADES)
        {
            grades[gradeCount++] = grade;
        }
        else
        {
            cout << "Maximum limit reached.\n";
        }
    }

    void calculateAverage()
    {
        if (gradeCount == 0)
        {
            average = 0.0;
            return;
        }
        int sum = 0;
        for (int i = 0; i < gradeCount; i++) sum += grades[i];
        average = static_cast<double>(sum) / gradeCount;
    }

    void displayInfo()
    {
        Person::displayInfo();
        cout << "\nClass: " << className;
        cout << "\nGrades: ";
        for (int i = 0; i < gradeCount; i++) cout << grades[i] << " ";
        cout << "\nAverage: " << average;
        cout << "\nAddress: " << address << "\nMobile: " << mobileNumber << "\n";
    }
    string getAddress() const { return address; }
    string getMobileNumber() const { return mobileNumber; }
    string getClassName() const { return className; }
    int getGradeCount() const { return gradeCount; }
    int getGrade(int index) const { return grades[index]; }
    double getAverage() const { return average; }

    static int getMaxGrade() { return MAX_GRADES; }
};

struct node
{
    Student student;
    node* next;
    node* prev;
};

class StudentList
{
private:
    node* head = NULL;
    node* tail = NULL;

public:
    void addStudent(Student s)
    {
        node* newnode = new node;
        newnode->student = s;
        newnode->next = NULL;
        newnode->prev = tail;

        if (!head)
        {
            head = tail = newnode;
        }
        else
        {
            tail->next = newnode;
            tail = newnode;
        }

        ofstream outfile("student_records.txt", ios::app);
        if (outfile.is_open())
        {
            s.calculateAverage();
            outfile << s.getID() << endl;
            outfile << s.getName() << endl;
            outfile << s.getClassName() << endl;
            outfile << s.getGradeCount() << endl;
            for (int i = 0; i < s.getGradeCount(); i++)
            {
                outfile << s.getGrade(i) << " ";
            }
            outfile << endl;
            outfile << s.getAverage() << endl;
            outfile << s.getAddress() << endl;
            outfile << s.getMobileNumber() << endl;
            outfile.close();
        }
    }

    void displayStudents()
    {
        node* temp = head;
        while (temp)
        {
            temp->student.displayInfo();
            cout << "-----------------\n";
            temp = temp->next;
        }
    }

    node* gethead() const { return head; }

    ~StudentList()
    {
        node* current = head;
        while (current)
        {
            node* next = current->next;
            delete current;
            current = next;
        }
    }
};

int main()
{
    StudentList studentList;
    int choice;

    do {
        cout << "\nSTUDENT MENU\n";
        cout << "1. Add Student\n";
        cout << "2. Display Students\n";
        cout << "3. Exit\n";
        cout << "Choice: ";
        cin >> choice;

        switch (choice) {
            case 1: {
                string name, address, mobile, className;
                int id, grade;

                cout << "Name: ";
                cin.ignore();
                getline(cin, name);
                cout << "ID: ";
                cin >> id;
                cin.ignore();
                cout << "Address: ";
                getline(cin, address);
                cout << "Mobile: ";
                getline(cin, mobile);
                cout << "Class: ";
                getline(cin, className);

                Student student(name, id, address, mobile, className);
                cout << "Enter test (-1 to stop):\n";
                for (int i = 0; i < Student::getMaxGrade(); i++) {
                    cout << "Test " << (i+1) << ": ";
                    cin >> grade;
                    if (grade == -1) break;
                    student.addGrade(grade);
                }

                student.calculateAverage();
                studentList.addStudent(student);
                break;
            }

            case 2:
                studentList.displayStudents();
                break;

            case 3:
                cout << "Exiting...\n";
                break;

            default:
                cout << "Invalid choice.\n";
        }

    } while (choice != 3);

    return 0;
}
