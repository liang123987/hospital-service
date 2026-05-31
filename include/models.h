#ifndef MODELS_H
#define MODELS_H

#define MAX_NAME_LEN 32
#define MAX_GENDER_LEN 8
#define MAX_PHONE_LEN 16
#define MAX_DEPT_LEN 32
#define MAX_TIME_LEN 32
#define MAX_DOCTOR_LEN 32
#define MAX_DEPARTMENTS 5

typedef enum {
    PATIENT_NORMAL = 1,
    PATIENT_ELDERLY = 2,
    PATIENT_EMERGENCY = 3,
    PATIENT_RETURN_VISIT = 4
} PatientType;

typedef enum {
    STATUS_WAITING = 1,
    STATUS_CALLING = 2,
    STATUS_SEEING = 3,
    STATUS_FINISHED = 4,
    STATUS_MISSED = 5,
    STATUS_CANCELLED = 6
} PatientStatus;

typedef enum {
    RECORD_PENDING = 0,
    RECORD_FINISHED = 1,
    RECORD_MISSED = 2,
    RECORD_CANCELLED = 3
} RecordResult;

typedef struct Patient {
    int patientId;
    char name[MAX_NAME_LEN];
    int age;
    char gender[MAX_GENDER_LEN];
    char phone[MAX_PHONE_LEN];
    char department[MAX_DEPT_LEN];
    int queueNo;
    PatientType type;
    PatientStatus status;
    char registerTime[MAX_TIME_LEN];
    char statusTime[MAX_TIME_LEN];
} Patient;

typedef struct PatientNode {
    Patient *patient;
    struct PatientNode *next;
} PatientNode;

typedef struct QueueNode {
    Patient *patient;
    struct QueueNode *next;
} QueueNode;

typedef struct Queue {
    QueueNode *front;
    QueueNode *rear;
    int size;
} Queue;

typedef struct Department {
    char name[MAX_DEPT_LEN];
    Queue emergencyQueue;
    Queue specialQueue;
    Queue normalQueue;
    Queue missedQueue;
    int finishedCount;
} Department;

typedef struct CallRecord {
    int recordId;
    char department[MAX_DEPT_LEN];
    int patientId;
    int queueNo;
    char doctor[MAX_DOCTOR_LEN];
    char callTime[MAX_TIME_LEN];
    RecordResult result;
    struct CallRecord *next;
} CallRecord;

typedef struct HospitalSystem {
    Department departments[MAX_DEPARTMENTS];
    int departmentCount;
    PatientNode *patients;
    CallRecord *records;
    int nextPatientId;
    int nextQueueNo;
    int nextRecordId;
} HospitalSystem;

const char *patient_type_name(PatientType type);
const char *patient_status_name(PatientStatus status);
const char *record_result_name(RecordResult result);
void current_time_string(char *buffer, int size);

#endif
