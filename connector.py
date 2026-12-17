import json
import os
import re
import secrets
import subprocess
from datetime import datetime, timezone
from pathlib import Path

import openpyxl
from flask import Flask, jsonify, request
from flask_cors import CORS
from werkzeug.security import check_password_hash

BASE_DIR = Path(__file__).resolve().parent
TEACHERS_FILE = Path(os.environ.get("TEACHERS_FILE", BASE_DIR / "teachers.xlsx"))
STUDENT_MANAGER = Path(os.environ.get(
    "STUDENT_MANAGER_EXE",
    BASE_DIR / ("student_manager.exe" if os.name == "nt" else "student_manager")
)).resolve()

# On Render, mount a persistent disk at /var/data and set STUDENT_DATA_FILE=/var/data/student_records.txt.
DATA_FILE = Path(os.environ.get("STUDENT_DATA_FILE", BASE_DIR / "student_records.txt")).resolve()
DATA_FILE.parent.mkdir(parents=True, exist_ok=True)

FRONTEND_ORIGIN = os.environ.get(
    "FRONTEND_ORIGIN",
    "https://kavim2203-hub.github.io"
).rstrip("/")

app = Flask(__name__)

CORS(
    app,
    resources={
        r"/api/*": {
            "origins": [
                FRONTEND_ORIGIN,
                # Any local dev server on any port (Live Server, python -m http.server, etc.)
                re.compile(r"^http://(localhost|127\.0\.0\.1)(:\d+)?$"),
                # Page opened directly from disk (file://) sends Origin: null
                "null",
            ]
        }
    },
    allow_headers=["Content-Type", "Authorization"],
    methods=["GET", "POST", "PUT", "DELETE", "OPTIONS"],
)


@app.after_request
def allow_private_network(resp):
    # Chrome/Edge: a public https page (e.g. GitHub Pages) calling a local server
    # needs this header on the preflight response, otherwise the POST is blocked.
    if request.headers.get("Access-Control-Request-Private-Network") == "true":
        resp.headers["Access-Control-Allow-Private-Network"] = "true"
    return resp

# In-memory sessions are suitable for a single running instance.
# They expire on server restart; users simply sign in again.
ACTIVE_SESSIONS = {}


def load_teachers():
    teachers = {}

    # Preferred public-deployment account: configure a password hash in the host settings.
    email = os.environ.get("TEACHER_EMAIL", "").strip().lower()
    password_hash = os.environ.get("TEACHER_PASSWORD_HASH", "").strip()
    if email and password_hash:
        teachers[email] = {
            "name": os.environ.get("TEACHER_NAME", "School Administrator"),
            "password_hash": password_hash,
            "department": os.environ.get("TEACHER_DEPARTMENT", ""),
            "role": "Admin",
        }

    # Optional additional accounts from Excel. Password cells must contain Werkzeug hashes.
    if not TEACHERS_FILE.exists():
        return teachers

    workbook = openpyxl.load_workbook(TEACHERS_FILE, read_only=True, data_only=True)
    try:
        sheet = workbook.active
        for row in sheet.iter_rows(min_row=2, values_only=True):
            row = list(row or [])
            row += [None] * (5 - len(row))
            name, email_value, password_value, department, role = row[:5]

            if not email_value or not password_value:
                continue

            normalized_email = str(email_value).strip().lower()
            # Environment-configured account takes precedence over the spreadsheet.
            teachers.setdefault(normalized_email, {
                "name": str(name or "").strip(),
                "password_hash": str(password_value).strip(),
                "department": str(department or "").strip(),
                "role": str(role or "Teacher").strip(),
            })
    finally:
        workbook.close()
    return teachers


def verify_teacher_password(stored_value, supplied_password):
    # Public deployment must use Werkzeug password hashes in teachers.xlsx.
    # Generate one locally with:
    # python -c "from werkzeug.security import generate_password_hash; print(generate_password_hash('YOUR_PASSWORD'))"
    if stored_value.startswith(("scrypt:", "pbkdf2:")):
        return check_password_hash(stored_value, supplied_password)
    return False


def require_auth():
    authorization = request.headers.get("Authorization", "")
    if not authorization.startswith("Bearer "):
        return None
    token = authorization.split(" ", 1)[1].strip()
    session = ACTIVE_SESSIONS.get(token)
    if not session:
        return None
    return session


def run_student_manager(args, stdin_text=None):
    if not STUDENT_MANAGER.exists():
        return 127, "", (
            f"Compiled C++ backend not found: {STUDENT_MANAGER}. "
            "Build student_manager.cpp before starting Flask."
        )

    env = os.environ.copy()
    env["STUDENT_DATA_FILE"] = str(DATA_FILE)

    try:
        result = subprocess.run(
            [str(STUDENT_MANAGER), *args],
            input=stdin_text,
            capture_output=True,
            text=True,
            cwd=str(BASE_DIR),
            env=env,
            timeout=15,
            check=False,
        )
        out, err = result.stdout.strip(), result.stderr.strip()
        if result.returncode != 0:
            print(f"[student_manager] args={args} exit={result.returncode} "
                  f"stdout={out!r} stderr={err!r}", flush=True)
        return result.returncode, out, err
    except subprocess.TimeoutExpired:
        return 124, "", "C++ backend timed out."
    except OSError as exc:
        return 126, "", f"Could not execute C++ backend: {exc}"


def backend_message(code, output, error, default):
    """Turn a failed C++ call into a readable message for the browser."""
    if output:
        try:
            data = json.loads(output)
            if isinstance(data, dict) and data.get("message"):
                return str(data["message"])
        except ValueError:
            pass
    if error:
        return error
    if output:
        return output
    return (f"{default} The C++ program exited with code {code} and printed nothing "
            f"(it likely crashed or is not built from the current student_manager.cpp: "
            f"{STUDENT_MANAGER}).")


def fields_line(body):
    def mark(level):
        item = body.get(level) or {}
        percentage = item.get("percentage")
        year = item.get("year")
        return (
            "NA" if percentage in (None, "") else str(percentage),
            "NA" if year in (None, "") else str(int(year)),
        )

    tenth_pct, tenth_year = mark("tenth")
    eleventh_pct, eleventh_year = mark("eleventh")
    twelfth_pct, twelfth_year = mark("twelfth")

    fields = [
        str(body.get("name", "")).strip(),
        str(body.get("batch", "")).strip(),
        str(body.get("status", "Studying")).strip(),
        str(body.get("stream", "")).strip(),
        str(body.get("address", "")).strip(),
        str(body.get("mobile", "")).strip(),
        tenth_pct, tenth_year,
        eleventh_pct, eleventh_year,
        twelfth_pct, twelfth_year,
    ]

    # The C++ file format is pipe-delimited; prevent fields from breaking it.
    fields = [value.replace("|", " ").replace("\n", " ").replace("\r", " ") for value in fields]
    return "|".join(fields) + "\n"


@app.get("/api/health")
def health():
    return jsonify({
        "status": "ok",
        "backend_exists": STUDENT_MANAGER.exists(),
        "time": datetime.now(timezone.utc).isoformat(),
    })


@app.post("/api/login")
def login():
    body = request.get_json(silent=True) or {}
    email = str(body.get("email", "")).strip().lower()
    password = str(body.get("password", ""))

    teacher = load_teachers().get(email)
    if not teacher or not verify_teacher_password(teacher["password_hash"], password):
        return jsonify({"success": False, "message": "Invalid email or password."}), 401

    token = secrets.token_urlsafe(36)
    ACTIVE_SESSIONS[token] = {
        "email": email,
        "name": teacher["name"],
        "department": teacher["department"],
        "role": teacher["role"],
        "loginAt": datetime.now(timezone.utc).isoformat(),
    }
    return jsonify({
        "success": True,
        "token": token,
        "name": teacher["name"],
        "department": teacher["department"],
    })


@app.post("/api/logout")
def logout():
    auth = request.headers.get("Authorization", "")
    if auth.startswith("Bearer "):
        ACTIVE_SESSIONS.pop(auth.split(" ", 1)[1].strip(), None)
    return jsonify({"success": True})


@app.get("/api/students")
def get_students():
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401

    code, output, error = run_student_manager(["list"])
    if code != 0:
        return jsonify({"message": backend_message(code, output, error, "C++ backend error")}), 500

    # Validate the backend response before returning it to the browser.
    import json
    try:
        records = json.loads(output or "[]")
        if not isinstance(records, list):
            raise ValueError("Expected a JSON array.")
    except (ValueError, TypeError):
        return jsonify({"message": "C++ backend returned invalid JSON."}), 500

    return jsonify(records)


@app.post("/api/students")
def add_student():
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401

    body = request.get_json(silent=True) or {}
    if not str(body.get("name", "")).strip():
        return jsonify({"message": "Name is required."}), 400

    try:
        input_line = fields_line(body)
    except (TypeError, ValueError) as exc:
        return jsonify({"message": str(exc)}), 400

    code, output, error = run_student_manager(["add"], stdin_text=input_line)
    if code != 0:
        return jsonify({"message": backend_message(code, output, error, "Failed to add student.")}), 400

    import json
    try:
        return jsonify(json.loads(output)), 201
    except ValueError:
        return jsonify({"message": "C++ backend returned invalid JSON."}), 500


@app.put("/api/students/<int:student_id>")
def update_student(student_id):
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401

    body = request.get_json(silent=True) or {}
    try:
        input_line = fields_line(body)
    except (TypeError, ValueError) as exc:
        return jsonify({"message": str(exc)}), 400

    code, output, error = run_student_manager(
        ["update", str(student_id)], stdin_text=input_line
    )
    if code != 0:
        status = 404 if "not found" in (output + error).lower() else 400
        return jsonify({"message": backend_message(code, output, error, "Failed to update student.")}), status

    import json
    try:
        return jsonify(json.loads(output))
    except ValueError:
        return jsonify({"message": "C++ backend returned invalid JSON."}), 500


@app.delete("/api/students/<int:student_id>")
def delete_student(student_id):
    if not require_auth():
        return jsonify({"message": "Unauthorized"}), 401

    code, output, error = run_student_manager(["delete", str(student_id)])
    if code != 0:
        status = 404 if "not found" in (output + error).lower() else 400
        return jsonify({"message": backend_message(code, output, error, "Failed to delete student.")}), status

    import json
    try:
        return jsonify(json.loads(output))
    except ValueError:
        return jsonify({"message": "C++ backend returned invalid JSON."}), 500


if __name__ == "__main__":
    # Initialize the storage file only if it does not exist.
    if not DATA_FILE.exists():
        code, output, error = run_student_manager(["seed"])
        if code != 0:
            raise RuntimeError(backend_message(code, output, error, "Could not initialize C++ storage."))
    app.run(host="0.0.0.0", port=int(os.environ.get("PORT", "5000")), debug=False)
