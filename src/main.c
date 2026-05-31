#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "models.h"
#include "storage.h"
#include "system.h"

static void show_menu(void);
static void handle_register(HospitalSystem *system);
static void handle_call(HospitalSystem *system);
static void handle_finish(HospitalSystem *system);
static void handle_missed(HospitalSystem *system);
static void handle_cancel(HospitalSystem *system);
static void handle_query(HospitalSystem *system);
static void handle_show_queue(HospitalSystem *system);
static int choose_department(HospitalSystem *system, char *department);
static PatientType choose_patient_type(void);
static void print_patient_detail(HospitalSystem *system, const Patient *patient);
static void read_line(const char *prompt, char *buffer, int size);
static int read_int(const char *prompt, int min, int max);
static void wait_enter(void);

int main(void) {
    HospitalSystem system;
    system_init(&system);
    storage_load(&system);

    int running = 1;
    while (running) {
        show_menu();
        int choice = read_int("请选择操作：", 0, 9);
        printf("\n");

        switch (choice) {
            case 1:
                handle_register(&system);
                break;
            case 2:
                handle_call(&system);
                break;
            case 3:
                handle_finish(&system);
                break;
            case 4:
                handle_missed(&system);
                break;
            case 5:
                handle_cancel(&system);
                break;
            case 6:
                handle_query(&system);
                break;
            case 7:
                handle_show_queue(&system);
                break;
            case 8:
                system_print_records(&system);
                break;
            case 9:
                system_print_statistics(&system);
                break;
            case 0:
                running = 0;
                break;
            default:
                printf("输入错误。\n");
                break;
        }

        if (running) {
            wait_enter();
        }
    }

    if (!storage_save(&system)) {
        printf("数据保存失败，请检查 data 目录权限。\n");
    } else {
        printf("数据已保存，系统退出。\n");
    }
    system_free(&system);
    return 0;
}

static void show_menu(void) {
    printf("\n========== 医院门诊叫号服务 ==========\n");
    printf("1. 患者挂号\n");
    printf("2. 医生叫号\n");
    printf("3. 完成就诊\n");
    printf("4. 过号处理\n");
    printf("5. 退号处理\n");
    printf("6. 查询患者\n");
    printf("7. 查看科室队列\n");
    printf("8. 查看叫号记录\n");
    printf("9. 查看统计信息\n");
    printf("0. 退出系统\n");
}

static void handle_register(HospitalSystem *system) {
    Patient patient;
    memset(&patient, 0, sizeof(Patient));

    patient.patientId = read_int("患者编号（输入 0 自动生成）：", 0, 999999);
    if (patient.patientId > 0 && system_find_patient_by_id(system, patient.patientId) != NULL) {
        printf("患者编号已存在，挂号失败。\n");
        return;
    }

    read_line("姓名：", patient.name, MAX_NAME_LEN);
    patient.age = read_int("年龄：", 1, 130);
    read_line("性别：", patient.gender, MAX_GENDER_LEN);
    read_line("手机号：", patient.phone, MAX_PHONE_LEN);
    if (patient.name[0] == '\0' || patient.phone[0] == '\0') {
        printf("姓名和手机号不能为空，挂号失败。\n");
        return;
    }

    if (!choose_department(system, patient.department)) {
        printf("科室选择失败。\n");
        return;
    }
    patient.type = choose_patient_type();

    Patient *stored = system_register_patient(system, patient);
    if (stored == NULL) {
        printf("挂号失败。\n");
        return;
    }

    printf("挂号成功：患者ID %d，排队号码 %d，科室 %s，类型 %s。\n",
           stored->patientId,
           stored->queueNo,
           stored->department,
           patient_type_name(stored->type));
}

static void handle_call(HospitalSystem *system) {
    char department[MAX_DEPT_LEN];
    char doctor[MAX_DOCTOR_LEN];

    if (!choose_department(system, department)) {
        return;
    }
    read_line("医生或窗口编号：", doctor, MAX_DOCTOR_LEN);
    if (doctor[0] == '\0') {
        strncpy(doctor, "默认窗口", MAX_DOCTOR_LEN - 1);
    }

    Patient *patient = system_call_next(system, department, doctor);
    if (patient == NULL) {
        printf("当前科室无候诊患者。\n");
        return;
    }

    printf("当前叫号：科室 %s，号码 %d，患者 %s，窗口 %s，时间 %s。\n",
           patient->department,
           patient->queueNo,
           patient->name,
           doctor,
           patient->statusTime);
}

static void handle_finish(HospitalSystem *system) {
    int queueNo = read_int("请输入完成就诊的排队号码：", 1, 999999);
    if (system_finish_patient(system, queueNo)) {
        printf("已完成就诊。\n");
    } else {
        printf("处理失败：患者不存在或当前不处于就诊中状态。\n");
    }
}

static void handle_missed(HospitalSystem *system) {
    int queueNo = read_int("请输入过号患者排队号码：", 1, 999999);
    printf("1. 加入过号等待队列\n");
    printf("2. 重新加入原优先级队尾\n");
    int mode = read_int("请选择处理方式：", 1, 2);
    if (system_mark_missed(system, queueNo, mode == 2)) {
        printf("过号处理完成。\n");
    } else {
        printf("处理失败：患者不存在或当前不处于就诊中状态。\n");
    }
}

static void handle_cancel(HospitalSystem *system) {
    int queueNo = read_int("请输入退号患者排队号码：", 1, 999999);
    if (system_cancel_patient(system, queueNo)) {
        printf("退号成功。\n");
    } else {
        printf("退号失败：患者不存在，或已就诊/正在就诊/已退号。\n");
    }
}

static void handle_query(HospitalSystem *system) {
    printf("1. 按排队号码查询\n");
    printf("2. 按患者编号查询\n");
    printf("3. 按姓名查询\n");
    printf("4. 按手机号查询\n");
    int choice = read_int("请选择查询方式：", 1, 4);

    if (choice == 1) {
        int queueNo = read_int("排队号码：", 1, 999999);
        Patient *patient = system_find_patient_by_queue_no(system, queueNo);
        if (patient == NULL) {
            printf("患者不存在。\n");
        } else {
            print_patient_detail(system, patient);
        }
    } else if (choice == 2) {
        int patientId = read_int("患者编号：", 1, 999999);
        Patient *patient = system_find_patient_by_id(system, patientId);
        if (patient == NULL) {
            printf("患者不存在。\n");
        } else {
            print_patient_detail(system, patient);
        }
    } else if (choice == 3) {
        char name[MAX_NAME_LEN];
        read_line("姓名：", name, MAX_NAME_LEN);
        system_find_patients_by_name(system, name);
    } else {
        char phone[MAX_PHONE_LEN];
        read_line("手机号：", phone, MAX_PHONE_LEN);
        system_find_patients_by_phone(system, phone);
    }
}

static void handle_show_queue(HospitalSystem *system) {
    char department[MAX_DEPT_LEN];
    if (choose_department(system, department)) {
        system_print_department_queue(system, department);
    }
}

static int choose_department(HospitalSystem *system, char *department) {
    printf("请选择科室：\n");
    system_print_departments(system);
    int index = read_int("科室编号：", 1, system->departmentCount);
    strncpy(department, system->departments[index - 1].name, MAX_DEPT_LEN - 1);
    department[MAX_DEPT_LEN - 1] = '\0';
    return 1;
}

static PatientType choose_patient_type(void) {
    printf("请选择患者类型：\n");
    printf("1. 普通\n");
    printf("2. 老人\n");
    printf("3. 急诊\n");
    printf("4. 复诊\n");
    return (PatientType)read_int("类型编号：", 1, 4);
}

static void print_patient_detail(HospitalSystem *system, const Patient *patient) {
    int waitingBefore = system_waiting_before(system, patient);
    printf("患者编号：%d\n", patient->patientId);
    printf("排队号码：%d\n", patient->queueNo);
    printf("姓名：%s\n", patient->name);
    printf("年龄：%d\n", patient->age);
    printf("性别：%s\n", patient->gender);
    printf("手机号：%s\n", patient->phone);
    printf("科室：%s\n", patient->department);
    printf("类型：%s\n", patient_type_name(patient->type));
    printf("状态：%s\n", patient_status_name(patient->status));
    printf("挂号时间：%s\n", patient->registerTime);
    printf("状态更新时间：%s\n", patient->statusTime);
    if (patient->status == STATUS_WAITING || patient->status == STATUS_MISSED) {
        printf("前方等待人数：%d\n", waitingBefore < 0 ? 0 : waitingBefore);
    }
}

static void read_line(const char *prompt, char *buffer, int size) {
    printf("%s", prompt);
    if (fgets(buffer, size, stdin) == NULL) {
        buffer[0] = '\0';
        return;
    }
    size_t length = strlen(buffer);
    while (length > 0 && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
        buffer[length - 1] = '\0';
        length--;
    }
}

static int read_int(const char *prompt, int min, int max) {
    char buffer[64];
    char *end = NULL;
    long value;

    while (1) {
        printf("%s", prompt);
        if (fgets(buffer, sizeof(buffer), stdin) == NULL) {
            clearerr(stdin);
            continue;
        }
        value = strtol(buffer, &end, 10);
        while (*end != '\0' && isspace((unsigned char)*end)) {
            end++;
        }
        if (end == buffer || *end != '\0' || value < min || value > max) {
            printf("输入无效，请输入 %d 到 %d 之间的整数。\n", min, max);
            continue;
        }
        return (int)value;
    }
}

static void wait_enter(void) {
    char buffer[8];
    printf("\n按回车继续...");
    fgets(buffer, sizeof(buffer), stdin);
}
