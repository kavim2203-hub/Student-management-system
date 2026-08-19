# Greenwood Public School — Student Management System

A teacher-only student records system, in three layers:

```
index.html  --HTTP-->  connector.py (Flask)  --subprocess-->  student_manager (C++)
  (website)              (thin bridge only)                     (real backend:
                                                                  owns the data,
                                                                  does add/update/
                                                                  delete/list)
```

**The C++ program is the actual backend.** It owns `student_records.txt` and
is the only thing that reads or writes it. Flask does not touch student
data itself — for every request it just runs the compiled C++ program as a
subprocess and forwards whatever JSON that program prints back to the
browser. Flask's only real job is teacher login (checked against
`teachers.xlsx`) and translating HTTP <-> command-line calls.

There is **no signup** anywhere — teachers are added by editing
`teachers.xlsx`, and only emails/passwords listed there can log in.

## Files

| File | Purpose |
|---|---|
| `index.html` | The website (login page + dashboard). |
| `connector.py` | Flask bridge: teacher login + HTTP-to-C++ translation. Nothing else. |
| `student_manager.cpp` | **The real backend.** Compile this — it does all student-record logic. |
| `teachers.xlsx` | Teacher (admin) accounts — **edit this to add/remove teachers**, no code changes needed. |
| `student_records.txt` | Auto-created by `student_manager` on first run; the actual data store. |
| `requirements.txt` | Python dependencies for `connector.py`. |

## How to run it

**1. Compile the C++ backend** (this is the important step — everything
else just talks to this binary):

```bash
# Linux / macOS
g++ -std=c++17 -O2 -o student_manager student_manager.cpp

# Windows (MinGW g++, or use "cl" from a Developer Command Prompt)
g++ -std=c++17 -O2 -o student_manager.exe student_manager.cpp
```

You can also use it standalone from the command line, no web server needed:

```bash
./student_manager seed                 # writes starter data if the file doesn't exist
./student_manager list                 # prints every student as JSON
echo "Name|Batch|Studying|Science|Addr|Mobile|90|2023|NA|NA|NA|NA" | ./student_manager add
echo "Name|Batch|Studying|Science|Addr|Mobile|90|2023|85|2024|NA|NA" | ./student_manager update 1
./student_manager delete 1
```

**2. Install the Python bridge's dependencies and start it:**

```bash
pip install -r requirements.txt
python connector.py
```

This serves the API at `http://localhost:5000` and, on first launch, asks
`student_manager` to seed some starter data if `student_records.txt`
doesn't exist yet.

> If `connector.py` can't find the compiled binary, set the
> `STUDENT_MANAGER_EXE` environment variable to its full path, e.g.
> `set STUDENT_MANAGER_EXE=C:\path\to\student_manager.exe` on Windows.

**3. Open `index.html`** directly in your browser. It talks to the backend
automatically.

## Managing teacher accounts

Open `teachers.xlsx`. Each row is one teacher:

| Name | Email | Password | Department | Role |
|---|---|---|---|---|
| Anitha Kumar | anitha.kumar@greenwood.edu | Anitha@123 | Mathematics | Admin |

- **Add a teacher:** add a new row.
- **Remove a teacher:** delete their row.
- **Change a password:** edit the Password column.
- Takes effect on the *next login* — the sheet is re-read every time someone signs in, no restart needed.

> Passwords are plain text in the spreadsheet, which is fine for an internal
> tool on a trusted machine/network but not for a public-facing deployment
> — for that you'd want hashed passwords and HTTPS.

**Sample logins already in the sheet:**
- `anitha.kumar@greenwood.edu` / `Anitha@123`
- `ravi.shankar@greenwood.edu` / `Ravi@2026`

## Login behavior

- Email + password only — no "sign up" link anywhere.
- Pressing **Enter** in either field submits the login form (it's a real
  `<form>` with `onsubmit`), so a teacher never has to reach for the mouse.
- A wrong email/password shows an inline error instead of a browser alert.

## Student records

Each student has: **name, batch** (e.g. `2023-2026`, works for any year —
nothing is hard-coded to one academic year), **status** (Studying/Graduated),
**stream** (Science/Commerce/Arts), **address, mobile**, and separate
**10th / 11th / 12th percentage + year-of-passing** fields, so the system
tracks a student's whole academic history, not just their current class.

Teachers can filter by batch, stream, and status, search by name, add/edit/
delete records, and export the current list to `.xlsx` from the dashboard.

## Data file format

`student_records.txt` stores each student as 10 plain lines (id, name,
batch, status, stream, address, mobile, then one `"percentage year"` line
per class level — `NA NA` if that level isn't filled in yet). It's
human-readable, and `student_manager` rewrites the whole file on every
update/delete, which keeps the logic simple (same load-modify-save pattern
as the original `StudentList` class, just no longer append-only).

## Images

- The school crest and login-page illustration are original inline SVG —
  no external image files to manage or lose.
- Each student row shows a generated initials avatar from `ui-avatars.com`
  (a free public avatar API), so the table doesn't feel bare without real
  student photos.

## What changed from the very first version

- Student CRUD moved from an append-only console program into
  `student_manager`, a command-line tool the website can drive — same
  language, same file-based storage idea, now with real update/delete.
- "Grades" (an arbitrary test-score list) became explicit **10th / 11th /
  12th percentage + year** fields.
- Nothing is hard-coded to "2025-2026" anymore — `batch` is per-student,
  with a filter on the dashboard, so one install covers every year group.
- `connector.py` replaces the old `app.py`: same idea (a Flask bridge to
  the frontend) but now it delegates all data logic to the C++ program
  instead of reading the file itself.
