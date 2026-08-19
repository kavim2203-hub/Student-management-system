"""
Student Management System - Connector
--------------------------------------
This is a thin HTTP bridge, nothing more. All student-data logic — storage,
add, update, delete, listing — lives in the compiled C++ program
(student_manager.cpp -> student_manager / student_manager.exe). This file
only:
  1. Handles teacher login by checking teachers.xlsx (no signup route exists).
  2. Translates each HTTP request into a call to the student_manager
     executable and forwards its JSON output straight back to the website.

Run:
    pip install -r requirements.txt
    g++ -std=c++17 -O2 -o student_manager student_manager.cpp      (Linux/Mac)
    g++ -std=c++17 -O2 -o student_manager.exe student_manager.cpp  (Windows)
    python connector.py
Server starts on http://localhost:5000
"""

import json
import os
import secrets
import subprocess
import sys
from datetime import datetime

import openpyxl
from flask import Flask, jsonify, request
from flask_cors import CORS

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
TEACHERS_FILE = os.path.join(BASE_DIR, "teachers.xlsx")

# Pick the right executable name for the platform. Override with the
# STUDENT_MANAGER_EXE environment variable if you put the binary elsewhere.
_default_exe = "student_manager.exe" if sys.platform.startswith("win") else "./student_manager"
STUDENT_MANAGER = os.environ.get("STUDENT_MANAGER_EXE", os.path.join(BASE_DIR, _default_exe.lstrip("./")))

app = Flask(__name__)
CORS(app)

ACTIVE_SESSIONS = {}  # {token: {"email":..., "name":...}}


# ---------------------------------------------------------------------------
# Teachers (Excel is the source of truth, re-read on every login)
# ---------------------------------------------------------------------------
def load_teachers():
    teachers = {}
    if not os.path.exists(TEACHERS_FILE):
        return teachers
    wb = openpyxl.load_workbook(TEACHERS_FILE, data_only=True)
    ws = wb.active
    rows = list(ws.iter_rows(values_only=True))
    for row in rows[1:]:
        if not row or row[0] is None:
            continue
        name, email, password, department, role = (list(row) + [None] * 5)[:5]
        if email is None or password is None:
            continue
        teachers[str(email).strip().lower()] = {
            "name": str(name).strip() if name else "",
            "password": str(password),
            "department": str(department) if department else "",
            "role": str(role) if role else "Admin",
        }
    return teachers


def require_auth():
    auth = request.headers.get("Authorization", "")
    if not auth.startswith("Bearer "):
        return None
    token = auth.split(" ", 1)[1].strip()
    return ACTIVE_SESSIONS.get(token)


# ---------------------------------------------------------------------------
# Bridge to the C++ backend
# ---------------------------------------------------------------------------
def run_student_manager(args, stdin_text=None):
    """Runs the compiled C++ program and returns (exit_code, stdout_text)."""
    if not os.path.exists(STUDENT_MANAGER) and not STUDENT_MANAGER.startswith("./"):
        pass  # PATH lookup will handle it; existence check below still applies for local paths
    try:
        result = subprocess.run(
            [STUDENT_MANAGER] + args,
            input=stdin_text,
            capture_output=True,
            text=True,
            cwd=BASE_DIR,
            timeout=10,
        )
        return result.returncode, result.stdout.strip(), result.stderr.strip()
    except FileNotFoundError:
        return 127, "", (
            f"Could not find the compiled backend at '{STUDENT_MANAGER}'. "
            "Compile student_manager.cpp first (see README)."
        )


def fields_line(body):
    """Turns a student JSON payload into the pipe-delimited line the C++
    program expects: name|batch|status|stream|address|mobile|
    tenthPct|tenthYear|eleventhPct|eleventhYear|twelfthPct|twelfthYear"""
    def mark(level):
        m = body.get(level) or {}
        pct = m.get("percentage")
        year = m.get("year")
        return (
            "NA" if pct in (None, "") else str(pct),
            "NA" if year in (None, "") else str(int(year)),
        )

    tenth_pct, tenth_year = mark("tenth")
    eleventh_pct, eleventh_year = mark("eleventh")
    twelfth_pct, twelfth_year = mark("twelfth")

    fields = [
        str(body.get("name", "")),
        str(body.get("batch", "")),
        str(body.get("status", "Studying")),
        str(body.get("stream", "")),
        str(body.get("address", "")),
        str(body.get("mobile", "")),
        tenth_pct, tenth_year,
        eleventh_pct, eleventh_year,
        twelfth_pct, twelfth_year,
    ]
    # Guard against '|' breaking the line format (the C++ side also sanitizes).
    fields = [f.replace("|", " ") for f in fields]
    return "|".join(fields) + "\n"


# ---------------------------------------------------------------------------
# Routes
# ---------------------------------------------------------------------------
@app.route("/api/login", methods=["POST"])
def login():
    body = request.get_json(silent=True) or {}
    email = str(body.get("email", "")).strip().lower()
    password = str(body.get("password", ""))

    teachers = load_teachers()
    teacher = teachers.get(email)

    if not teacher or teacher["password"] != password:
        return jsonify({"success": False, "message": "Invalid email or password."}), 401

    token = secrets.token_hex(24)
    ACTIVE_SESSIONS[token] = {
        "email": email, "name": teacher["name"],
        "department": teacher["department"], "loginAt": datetime.now().isoformat(),
    }
    return jsonify({"success": True, "token": token, "name": teacher["name"], "department": teacher["department"]})


@app.route("/api/logout", methods=["POST"])
def logout():
    auth = request.headers.get("Authorization", "")
    if auth.startswith("Bearer "):
        ACTIVE_SESSIONS.pop(auth.split(" ", 1)[1].strip(), None)
    return jsonify({"success": True})


@app.route("/api/students", methods=["GET"])
def get_students():
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401
    code, out, err = run_student_manager(["list"])
    if code != 0:
        return jsonify({"message": err or "Backend error"}), 500
    return app.response_class(out or "[]", mimetype="application/json")


@app.route("/api/students", methods=["POST"])
def add_student():
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401
    body = request.get_json(silent=True) or {}
    if not str(body.get("name", "")).strip():
        return jsonify({"message": "Name is required."}), 400
    code, out, err = run_student_manager(["add"], stdin_text=fields_line(body))
    if code != 0:
        return jsonify({"message": err or out or "Failed to add student."}), 400
    return app.response_class(out, mimetype="application/json", status=201)


@app.route("/api/students/<int:student_id>", methods=["PUT"])
def update_student(student_id):
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401
    body = request.get_json(silent=True) or {}
    code, out, err = run_student_manager(["update", str(student_id)], stdin_text=fields_line(body))
    if code != 0:
        return jsonify({"message": err or out or "Student not found."}), 404
    return app.response_class(out, mimetype="application/json")


@app.route("/api/students/<int:student_id>", methods=["DELETE"])
def delete_student(student_id):
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401
    code, out, err = run_student_manager(["delete", str(student_id)])
    if code != 0:
        return jsonify({"message": err or out or "Student not found."}), 404
    return app.response_class(out, mimetype="application/json")


if __name__ == "__main__":
    run_student_manager(["seed"])  # only writes data if the file doesn't exist yet
    app.run(debug=True, port=5000)
