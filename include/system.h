#ifndef SYSTEM_H
#define SYSTEM_H

#include "models.h"

void system_init(HospitalSystem *system);
void system_free(HospitalSystem *system);

Department *system_find_department(HospitalSystem *system, const char *name);
int system_department_exists(HospitalSystem *system, const char *name);
void system_print_departments(const HospitalSystem *system);

Patient *system_register_patient(HospitalSystem *system, Patient patient);
Patient *system_call_next(HospitalSystem *system, const char *departmentName, const char *doctor);
int system_finish_patient(HospitalSystem *system, int queueNo);
int system_mark_missed(HospitalSystem *system, int queueNo, int requeueToTail);
int system_cancel_patient(HospitalSystem *system, int queueNo);

Patient *system_find_patient_by_id(HospitalSystem *system, int patientId);
Patient *system_find_patient_by_queue_no(HospitalSystem *system, int queueNo);
void system_find_patients_by_name(HospitalSystem *system, const char *name);
void system_find_patients_by_phone(HospitalSystem *system, const char *phone);

int system_waiting_before(HospitalSystem *system, const Patient *patient);
void system_print_department_queue(HospitalSystem *system, const char *departmentName);
void system_print_records(const HospitalSystem *system);
void system_print_statistics(HospitalSystem *system);

void system_add_record(HospitalSystem *system, const Patient *patient, const char *doctor, RecordResult result);
int system_update_latest_record(HospitalSystem *system, int queueNo, RecordResult result);

#endif
