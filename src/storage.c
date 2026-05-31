#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "queue.h"
#include "storage.h"
#include "system.h"

#define PATIENT_FILE "data/patients.dat"
#define RECORD_FILE "data/records.dat"

static void append_patient_node(HospitalSystem *system, Patient *patient);
static void append_record_node(HospitalSystem *system, CallRecord *record);
static Queue *queue_for_loaded_patient(Department *department, PatientType type);
static void load_patients(HospitalSystem *system);
static void load_records(HospitalSystem *system);
static void strip_newline(char *text);

int storage_load(HospitalSystem *system) {
    load_patients(system);
    load_records(system);
    return 1;
}

int storage_save(const HospitalSystem *system) {
    mkdir("data", 0775);

    FILE *patientFile = fopen(PATIENT_FILE, "w");
    if (patientFile == NULL) {
        return 0;
    }

    PatientNode *patientNode = system->patients;
    while (patientNode != NULL) {
        Patient *patient = patientNode->patient;
        fprintf(patientFile,
                "%d|%s|%d|%s|%s|%s|%d|%d|%d|%s|%s\n",
                patient->patientId,
                patient->name,
                patient->age,
                patient->gender,
                patient->phone,
                patient->department,
                patient->queueNo,
                patient->type,
                patient->status,
                patient->registerTime,
                patient->statusTime);
        patientNode = patientNode->next;
    }
    fclose(patientFile);

    FILE *recordFile = fopen(RECORD_FILE, "w");
    if (recordFile == NULL) {
        return 0;
    }

    CallRecord *record = system->records;
    while (record != NULL) {
        fprintf(recordFile,
                "%d|%s|%d|%d|%s|%s|%d\n",
                record->recordId,
                record->department,
                record->patientId,
                record->queueNo,
                record->doctor,
                record->callTime,
                record->result);
        record = record->next;
    }
    fclose(recordFile);
    return 1;
}

static void load_patients(HospitalSystem *system) {
    FILE *file = fopen(PATIENT_FILE, "r");
    if (file == NULL) {
        return;
    }

    char line[512];
    while (fgets(line, sizeof(line), file) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') {
            continue;
        }

        Patient patient;
        memset(&patient, 0, sizeof(Patient));

        char *token = strtok(line, "|");
        if (token == NULL) continue;
        patient.patientId = atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        strncpy(patient.name, token, MAX_NAME_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        patient.age = atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        strncpy(patient.gender, token, MAX_GENDER_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        strncpy(patient.phone, token, MAX_PHONE_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        strncpy(patient.department, token, MAX_DEPT_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        patient.queueNo = atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        patient.type = (PatientType)atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        patient.status = (PatientStatus)atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) continue;
        strncpy(patient.registerTime, token, MAX_TIME_LEN - 1);

        token = strtok(NULL, "|");
        if (token != NULL) {
            strncpy(patient.statusTime, token, MAX_TIME_LEN - 1);
        }

        Patient *stored = (Patient *)malloc(sizeof(Patient));
        if (stored == NULL) {
            continue;
        }
        *stored = patient;
        append_patient_node(system, stored);

        Department *department = system_find_department(system, stored->department);
        if (department != NULL) {
            if (stored->status == STATUS_WAITING) {
                queue_push(queue_for_loaded_patient(department, stored->type), stored);
            } else if (stored->status == STATUS_MISSED) {
                queue_push(&department->missedQueue, stored);
            } else if (stored->status == STATUS_FINISHED) {
                department->finishedCount++;
            }
        }

        if (stored->patientId >= system->nextPatientId) {
            system->nextPatientId = stored->patientId + 1;
        }
        if (stored->queueNo >= system->nextQueueNo) {
            system->nextQueueNo = stored->queueNo + 1;
        }
    }

    fclose(file);
}

static void load_records(HospitalSystem *system) {
    FILE *file = fopen(RECORD_FILE, "r");
    if (file == NULL) {
        return;
    }

    char line[512];
    while (fgets(line, sizeof(line), file) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') {
            continue;
        }

        CallRecord *record = (CallRecord *)malloc(sizeof(CallRecord));
        if (record == NULL) {
            continue;
        }
        memset(record, 0, sizeof(CallRecord));

        char *token = strtok(line, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        record->recordId = atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        strncpy(record->department, token, MAX_DEPT_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        record->patientId = atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        record->queueNo = atoi(token);

        token = strtok(NULL, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        strncpy(record->doctor, token, MAX_DOCTOR_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        strncpy(record->callTime, token, MAX_TIME_LEN - 1);

        token = strtok(NULL, "|");
        if (token == NULL) {
            free(record);
            continue;
        }
        record->result = (RecordResult)atoi(token);
        record->next = NULL;

        append_record_node(system, record);
        if (record->recordId >= system->nextRecordId) {
            system->nextRecordId = record->recordId + 1;
        }
    }

    fclose(file);
}

static void append_patient_node(HospitalSystem *system, Patient *patient) {
    PatientNode *node = (PatientNode *)malloc(sizeof(PatientNode));
    if (node == NULL) {
        return;
    }
    node->patient = patient;
    node->next = NULL;

    if (system->patients == NULL) {
        system->patients = node;
        return;
    }

    PatientNode *tail = system->patients;
    while (tail->next != NULL) {
        tail = tail->next;
    }
    tail->next = node;
}

static void append_record_node(HospitalSystem *system, CallRecord *record) {
    if (system->records == NULL) {
        system->records = record;
        return;
    }

    CallRecord *tail = system->records;
    while (tail->next != NULL) {
        tail = tail->next;
    }
    tail->next = record;
}

static Queue *queue_for_loaded_patient(Department *department, PatientType type) {
    if (type == PATIENT_EMERGENCY) {
        return &department->emergencyQueue;
    }
    if (type == PATIENT_ELDERLY || type == PATIENT_RETURN_VISIT) {
        return &department->specialQueue;
    }
    return &department->normalQueue;
}

static void strip_newline(char *text) {
    size_t length = strlen(text);
    while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r')) {
        text[length - 1] = '\0';
        length--;
    }
}
