#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "queue.h"
#include "system.h"

static void patient_list_append(HospitalSystem *system, Patient *patient);
static Queue *queue_for_patient(Department *department, PatientType type);
static int remove_from_department_queues(Department *department, int queueNo);
static Patient *pop_next_from_department(Department *department);
static CallRecord *find_latest_record(HospitalSystem *system, int queueNo);
static void print_patient_line(const Patient *patient, int position);
static void print_queue_group(const Queue *queue, int *position);

const char *patient_type_name(PatientType type) {
    switch (type) {
        case PATIENT_NORMAL:
            return "普通";
        case PATIENT_ELDERLY:
            return "老人";
        case PATIENT_EMERGENCY:
            return "急诊";
        case PATIENT_RETURN_VISIT:
            return "复诊";
        default:
            return "未知";
    }
}

const char *patient_status_name(PatientStatus status) {
    switch (status) {
        case STATUS_WAITING:
            return "候诊中";
        case STATUS_CALLING:
            return "叫号中";
        case STATUS_SEEING:
            return "就诊中";
        case STATUS_FINISHED:
            return "已完成";
        case STATUS_MISSED:
            return "已过号";
        case STATUS_CANCELLED:
            return "已退号";
        default:
            return "未知";
    }
}

const char *record_result_name(RecordResult result) {
    switch (result) {
        case RECORD_PENDING:
            return "就诊中";
        case RECORD_FINISHED:
            return "就诊完成";
        case RECORD_MISSED:
            return "过号";
        case RECORD_CANCELLED:
            return "退号";
        default:
            return "未知";
    }
}

void current_time_string(char *buffer, int size) {
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    if (local == NULL) {
        snprintf(buffer, size, "unknown");
        return;
    }
    strftime(buffer, (size_t)size, "%Y-%m-%d %H:%M:%S", local);
}

void system_init(HospitalSystem *system) {
    const char *defaultDepartments[MAX_DEPARTMENTS] = {
        "内科", "外科", "儿科", "眼科", "口腔科"
    };

    memset(system, 0, sizeof(HospitalSystem));
    system->departmentCount = MAX_DEPARTMENTS;
    for (int i = 0; i < system->departmentCount; i++) {
        strncpy(system->departments[i].name, defaultDepartments[i], MAX_DEPT_LEN - 1);
        queue_init(&system->departments[i].emergencyQueue);
        queue_init(&system->departments[i].specialQueue);
        queue_init(&system->departments[i].normalQueue);
        queue_init(&system->departments[i].missedQueue);
        system->departments[i].finishedCount = 0;
    }
    system->patients = NULL;
    system->records = NULL;
    system->nextPatientId = 1;
    system->nextQueueNo = 1001;
    system->nextRecordId = 1;
}

void system_free(HospitalSystem *system) {
    for (int i = 0; i < system->departmentCount; i++) {
        queue_clear_nodes(&system->departments[i].emergencyQueue);
        queue_clear_nodes(&system->departments[i].specialQueue);
        queue_clear_nodes(&system->departments[i].normalQueue);
        queue_clear_nodes(&system->departments[i].missedQueue);
    }

    PatientNode *patientNode = system->patients;
    while (patientNode != NULL) {
        PatientNode *next = patientNode->next;
        free(patientNode->patient);
        free(patientNode);
        patientNode = next;
    }

    CallRecord *record = system->records;
    while (record != NULL) {
        CallRecord *next = record->next;
        free(record);
        record = next;
    }
}

Department *system_find_department(HospitalSystem *system, const char *name) {
    for (int i = 0; i < system->departmentCount; i++) {
        if (strcmp(system->departments[i].name, name) == 0) {
            return &system->departments[i];
        }
    }
    return NULL;
}

int system_department_exists(HospitalSystem *system, const char *name) {
    return system_find_department(system, name) != NULL;
}

void system_print_departments(const HospitalSystem *system) {
    for (int i = 0; i < system->departmentCount; i++) {
        printf("%d. %s\n", i + 1, system->departments[i].name);
    }
}

Patient *system_register_patient(HospitalSystem *system, Patient patient) {
    Department *department = system_find_department(system, patient.department);
    if (department == NULL) {
        return NULL;
    }

    Patient *stored = (Patient *)malloc(sizeof(Patient));
    if (stored == NULL) {
        return NULL;
    }

    if (patient.patientId <= 0) {
        patient.patientId = system->nextPatientId++;
    } else if (patient.patientId >= system->nextPatientId) {
        system->nextPatientId = patient.patientId + 1;
    }
    patient.queueNo = system->nextQueueNo++;
    patient.status = STATUS_WAITING;
    current_time_string(patient.registerTime, MAX_TIME_LEN);
    strncpy(patient.statusTime, patient.registerTime, MAX_TIME_LEN - 1);
    patient.statusTime[MAX_TIME_LEN - 1] = '\0';

    *stored = patient;
    patient_list_append(system, stored);
    if (!queue_push(queue_for_patient(department, stored->type), stored)) {
        return NULL;
    }
    return stored;
}

Patient *system_call_next(HospitalSystem *system, const char *departmentName, const char *doctor) {
    Department *department = system_find_department(system, departmentName);
    if (department == NULL) {
        return NULL;
    }

    Patient *patient = pop_next_from_department(department);
    if (patient == NULL) {
        return NULL;
    }

    patient->status = STATUS_SEEING;
    current_time_string(patient->statusTime, MAX_TIME_LEN);
    system_add_record(system, patient, doctor, RECORD_PENDING);
    return patient;
}

int system_finish_patient(HospitalSystem *system, int queueNo) {
    Patient *patient = system_find_patient_by_queue_no(system, queueNo);
    if (patient == NULL || patient->status != STATUS_SEEING) {
        return 0;
    }

    patient->status = STATUS_FINISHED;
    current_time_string(patient->statusTime, MAX_TIME_LEN);
    Department *department = system_find_department(system, patient->department);
    if (department != NULL) {
        department->finishedCount++;
    }
    system_update_latest_record(system, queueNo, RECORD_FINISHED);
    return 1;
}

int system_mark_missed(HospitalSystem *system, int queueNo, int requeueToTail) {
    Patient *patient = system_find_patient_by_queue_no(system, queueNo);
    if (patient == NULL || patient->status != STATUS_SEEING) {
        return 0;
    }

    Department *department = system_find_department(system, patient->department);
    if (department == NULL) {
        return 0;
    }

    patient->status = requeueToTail ? STATUS_WAITING : STATUS_MISSED;
    current_time_string(patient->statusTime, MAX_TIME_LEN);
    if (requeueToTail) {
        queue_push(queue_for_patient(department, patient->type), patient);
    } else {
        queue_push(&department->missedQueue, patient);
    }
    system_update_latest_record(system, queueNo, RECORD_MISSED);
    return 1;
}

int system_cancel_patient(HospitalSystem *system, int queueNo) {
    Patient *patient = system_find_patient_by_queue_no(system, queueNo);
    if (patient == NULL) {
        return 0;
    }
    if (patient->status == STATUS_FINISHED ||
        patient->status == STATUS_CANCELLED ||
        patient->status == STATUS_SEEING) {
        return 0;
    }

    Department *department = system_find_department(system, patient->department);
    if (department != NULL) {
        remove_from_department_queues(department, queueNo);
    }
    patient->status = STATUS_CANCELLED;
    current_time_string(patient->statusTime, MAX_TIME_LEN);
    system_add_record(system, patient, "退号窗口", RECORD_CANCELLED);
    return 1;
}

Patient *system_find_patient_by_id(HospitalSystem *system, int patientId) {
    PatientNode *current = system->patients;
    while (current != NULL) {
        if (current->patient->patientId == patientId) {
            return current->patient;
        }
        current = current->next;
    }
    return NULL;
}

Patient *system_find_patient_by_queue_no(HospitalSystem *system, int queueNo) {
    PatientNode *current = system->patients;
    while (current != NULL) {
        if (current->patient->queueNo == queueNo) {
            return current->patient;
        }
        current = current->next;
    }
    return NULL;
}

void system_find_patients_by_name(HospitalSystem *system, const char *name) {
    int found = 0;
    PatientNode *current = system->patients;
    while (current != NULL) {
        if (strcmp(current->patient->name, name) == 0) {
            print_patient_line(current->patient, system_waiting_before(system, current->patient));
            found = 1;
        }
        current = current->next;
    }
    if (!found) {
        printf("未找到姓名为 %s 的患者。\n", name);
    }
}

void system_find_patients_by_phone(HospitalSystem *system, const char *phone) {
    int found = 0;
    PatientNode *current = system->patients;
    while (current != NULL) {
        if (strcmp(current->patient->phone, phone) == 0) {
            print_patient_line(current->patient, system_waiting_before(system, current->patient));
            found = 1;
        }
        current = current->next;
    }
    if (!found) {
        printf("未找到手机号为 %s 的患者。\n", phone);
    }
}

int system_waiting_before(HospitalSystem *system, const Patient *patient) {
    Department *department = system_find_department(system, patient->department);
    if (department == NULL) {
        return -1;
    }

    if (patient->status == STATUS_MISSED) {
        return queue_count_before(&department->missedQueue, patient->queueNo);
    }
    if (patient->status != STATUS_WAITING) {
        return -1;
    }

    if (patient->type == PATIENT_EMERGENCY) {
        return queue_count_before(&department->emergencyQueue, patient->queueNo);
    }
    if (patient->type == PATIENT_ELDERLY || patient->type == PATIENT_RETURN_VISIT) {
        int before = queue_count_before(&department->specialQueue, patient->queueNo);
        return before < 0 ? -1 : department->emergencyQueue.size + before;
    }

    int before = queue_count_before(&department->normalQueue, patient->queueNo);
    if (before < 0) {
        return -1;
    }
    return department->emergencyQueue.size + department->specialQueue.size + before;
}

void system_print_department_queue(HospitalSystem *system, const char *departmentName) {
    Department *department = system_find_department(system, departmentName);
    if (department == NULL) {
        printf("科室不存在。\n");
        return;
    }

    int position = 1;
    printf("\n[%s] 当前队列\n", department->name);
    printf("%-8s %-8s %-8s %-10s %-20s %-6s\n", "号码", "姓名", "类型", "状态", "挂号时间", "位置");
    print_queue_group(&department->emergencyQueue, &position);
    print_queue_group(&department->specialQueue, &position);
    print_queue_group(&department->normalQueue, &position);
    if (position == 1) {
        printf("当前无候诊患者。\n");
    }
    if (!queue_is_empty(&department->missedQueue)) {
        printf("\n过号等待队列\n");
        position = 1;
        print_queue_group(&department->missedQueue, &position);
    }
}

void system_print_records(const HospitalSystem *system) {
    if (system->records == NULL) {
        printf("暂无叫号记录。\n");
        return;
    }

    printf("%-6s %-8s %-8s %-8s %-10s %-20s %-10s\n",
           "编号", "科室", "患者ID", "号码", "窗口", "时间", "结果");
    CallRecord *record = system->records;
    while (record != NULL) {
        printf("%-6d %-8s %-8d %-8d %-10s %-20s %-10s\n",
               record->recordId,
               record->department,
               record->patientId,
               record->queueNo,
               record->doctor,
               record->callTime,
               record_result_name(record->result));
        record = record->next;
    }
}

void system_print_statistics(HospitalSystem *system) {
    int total = 0;
    int missed = 0;
    int cancelled = 0;
    int waiting = 0;

    PatientNode *current = system->patients;
    while (current != NULL) {
        total++;
        if (current->patient->status == STATUS_MISSED) {
            missed++;
        } else if (current->patient->status == STATUS_CANCELLED) {
            cancelled++;
        } else if (current->patient->status == STATUS_WAITING) {
            waiting++;
        }
        current = current->next;
    }

    printf("今日挂号总人数：%d\n", total);
    printf("当前候诊总人数：%d\n", waiting);
    printf("过号人数：%d\n", missed);
    printf("退号人数：%d\n", cancelled);
    printf("\n各科室统计：\n");
    for (int i = 0; i < system->departmentCount; i++) {
        Department *department = &system->departments[i];
        int deptWaiting = department->emergencyQueue.size +
                          department->specialQueue.size +
                          department->normalQueue.size;
        printf("%-8s 候诊:%-3d 过号:%-3d 已就诊:%-3d\n",
               department->name,
               deptWaiting,
               department->missedQueue.size,
               department->finishedCount);
    }
}

void system_add_record(HospitalSystem *system, const Patient *patient, const char *doctor, RecordResult result) {
    CallRecord *record = (CallRecord *)malloc(sizeof(CallRecord));
    if (record == NULL) {
        return;
    }

    record->recordId = system->nextRecordId++;
    strncpy(record->department, patient->department, MAX_DEPT_LEN - 1);
    record->department[MAX_DEPT_LEN - 1] = '\0';
    record->patientId = patient->patientId;
    record->queueNo = patient->queueNo;
    strncpy(record->doctor, doctor, MAX_DOCTOR_LEN - 1);
    record->doctor[MAX_DOCTOR_LEN - 1] = '\0';
    current_time_string(record->callTime, MAX_TIME_LEN);
    record->result = result;
    record->next = NULL;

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

int system_update_latest_record(HospitalSystem *system, int queueNo, RecordResult result) {
    CallRecord *record = find_latest_record(system, queueNo);
    if (record == NULL) {
        return 0;
    }
    record->result = result;
    return 1;
}

static void patient_list_append(HospitalSystem *system, Patient *patient) {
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

static Queue *queue_for_patient(Department *department, PatientType type) {
    if (type == PATIENT_EMERGENCY) {
        return &department->emergencyQueue;
    }
    if (type == PATIENT_ELDERLY || type == PATIENT_RETURN_VISIT) {
        return &department->specialQueue;
    }
    return &department->normalQueue;
}

static int remove_from_department_queues(Department *department, int queueNo) {
    int removed = 0;
    removed |= queue_remove_by_queue_no(&department->emergencyQueue, queueNo);
    removed |= queue_remove_by_queue_no(&department->specialQueue, queueNo);
    removed |= queue_remove_by_queue_no(&department->normalQueue, queueNo);
    removed |= queue_remove_by_queue_no(&department->missedQueue, queueNo);
    return removed;
}

static Patient *pop_next_from_department(Department *department) {
    Patient *patient = queue_pop(&department->emergencyQueue);
    if (patient != NULL) {
        return patient;
    }
    patient = queue_pop(&department->specialQueue);
    if (patient != NULL) {
        return patient;
    }
    patient = queue_pop(&department->normalQueue);
    if (patient != NULL) {
        return patient;
    }
    return queue_pop(&department->missedQueue);
}

static CallRecord *find_latest_record(HospitalSystem *system, int queueNo) {
    CallRecord *current = system->records;
    CallRecord *latest = NULL;
    while (current != NULL) {
        if (current->queueNo == queueNo) {
            latest = current;
        }
        current = current->next;
    }
    return latest;
}

static void print_patient_line(const Patient *patient, int waitingBefore) {
    printf("患者ID:%d 号码:%d 姓名:%s 科室:%s 类型:%s 状态:%s 前方等待:%d 挂号:%s\n",
           patient->patientId,
           patient->queueNo,
           patient->name,
           patient->department,
           patient_type_name(patient->type),
           patient_status_name(patient->status),
           waitingBefore < 0 ? 0 : waitingBefore,
           patient->registerTime);
}

static void print_queue_group(const Queue *queue, int *position) {
    QueueNode *current = queue->front;
    while (current != NULL) {
        Patient *patient = current->patient;
        printf("%-8d %-8s %-8s %-10s %-20s %-6d\n",
               patient->queueNo,
               patient->name,
               patient_type_name(patient->type),
               patient_status_name(patient->status),
               patient->registerTime,
               *position);
        (*position)++;
        current = current->next;
    }
}
