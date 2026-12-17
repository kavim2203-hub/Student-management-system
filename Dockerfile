FROM python:3.12-slim

RUN apt-get update \
    && apt-get install -y --no-install-recommends g++ \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY connector.py .
COPY student_manager.cpp .

RUN g++ -std=c++17 -O2 -Wall -Wextra -pedantic \
    -o /app/student_manager /app/student_manager.cpp \
    && chmod +x /app/student_manager

ENV STUDENT_MANAGER_EXE=/app/student_manager
ENV STUDENT_DATA_FILE=/var/data/student_records.txt
ENV PORT=10000

CMD ["sh", "-c", "mkdir -p /var/data && gunicorn --bind 0.0.0.0:${PORT} --workers 1 --threads 4 --timeout 30 connector:app"]
