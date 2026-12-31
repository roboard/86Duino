#include "myeva.h"

#include "utility/tinyxml2.h"

using namespace tinyxml2;

#define UNSUPPORT        (0)
#define SLAVE_DIQ        (1)
#define SLAVE_HID        (2)
#define SLAVE_LCD        (3)
#define SLAVE_OPF        (4)
#define SLAVE_MOTOR      (5)
#define SLAVE_MONITOR    (6)
#define SLAVE_SENSOR     (7)
#define SLAVE_AIQ        (8)
#define SLAVE_CIQ        (9)
#define SLAVE_ACP        (10)
#define THIRD_SLAVE_DIQ  (11)

// DD List Function SubType
#define FS_COUNTER   (0)
#define FS_VOLTAGE   (1)
#define FS_ANALOG    (2)
#define FS_POWER     (3)

#define CIA402_TYPE  (10)
#define _3AXIS_TYPE  (11)

extern char* userInternalResourcePath;
char eniPath[256];
char evaPath[256];

typedef struct _CiA402Data {
    unsigned long cia402_PPR[3];
    int cia402_homingMode[3];
    double cia402_homing_v[3];
    double cia402_homing_acc[3];
    double cia402_max_v[3];
    double cia402_max_acc[3];
    double cia402_max_dec[3];
    double cia402_default_v[3];
    double cia402_default_acc[3];
} CiA402Data;

typedef struct {

    char       *ObjectName;
    uint32_t    VendorId;
    uint32_t    ProductCode;
    uint16_t    AliasId;
    uint16_t    SlaveId;
    bool        haveMCU;
    double      Is;
    double      Ip;
    int         EoE;
    char*       EoEMAC;
    char*       EoEIP;
    char*       EoESubnetIP;
    char*       EoEGatewayIP;
    char*       EoEDNSIP;
    uint32_t    MaxSerial;
    uint32_t    MaxLcm;
    uint32_t    MaxMpg;
    uint32_t    MaxKeypad;
    uint32_t    MaxBuzzerPin;
    uint32_t    MaxLcd;
    uint32_t    MaxMicrophone;
    uint32_t    MaxSpeaker;
    uint32_t    MaxCounterPin;
    uint32_t    MaxVoltagePin;
    uint32_t    MaxMachine;
    uint32_t    MaxServo;
    uint32_t    MaxEncoder;
    uint32_t    MaxEMSensor;
    uint32_t    MaxForceSensor;
    uint32_t    MaxDO;
    uint32_t    MaxDI;
    uint32_t    MaxAO;
    uint32_t    MaxAI;
    uint32_t    MaxVP;
    uint32_t    MaxVS;
    int         Type;
    int        *MappingSerial;
    int        *MappingLcm;
    int        *MappingMpg;
    int        *MappingKeypad;
    int        *MappingBuzzerPin;
    int        *MappingLcd;
    int        *MappingMicrophone;
    int        *MappingSpeaker;
    int        *MappingCounterPin;
    int        *MappingVoltagePin;
    int        *MappingMachine;
    int        *MappingServo;
    int        *MappingEncoder;
    int        *MappingEMSensor;
    int        *MappingForceSensor;
    int        *MappingDO;
    int        *MappingDI;
    int        *MappingAO;
    int        *MappingAI;
    int        *MappingVP;
    int        *MappingVS;
    void       *PrivateObj;
    void       *PrivateData;

} _MyEcatSlaveSetting;

typedef struct myecat_setting {

    char  *ObjectName;
    char  *ENIName;
    bool  Redundant;
    bool  IgnoreOverride;
    bool  SyncSafeOP;
    bool  AutoRestart;
    int   DcMode;
    int   EoE;
    char* EoEMAC;  
    char* EoEIP;
    char* EoESubnetIP;
    char* EoEGatewayIP;
    char* EoEDNSIP;
    int   lanToEoE;
    int   serialTAPToEoE;
    uint64_t CycleTime;
    uint32_t MaxDigitalPins;
    uint32_t MaxLcds;
    uint32_t MaxSerials;
    uint32_t MaxLcms;
    uint32_t MaxMpgs;
    uint32_t MaxBuzzerPins;
    uint32_t MaxKeypads;
    uint32_t MaxIntegerDataPins;
    uint32_t MaxMicrophones;
    uint32_t MaxSpeakers;
    uint32_t MaxDecimalDataPins;
    uint32_t MaxMachines;
    uint32_t MaxEncoders;
    uint32_t MaxServos;
    uint32_t MaxEMSensors;
    uint32_t MaxForceSensors;
    uint16_t SlaveCount;
    _MyEcatSlaveSetting *Slave;

} _MyEcatSetting;

static inline int getBoolAttribute(XMLElement *root, const char *token, void *pValue)
{
    return (root->QueryBoolAttribute(token, (bool*)pValue) > 0) ? 0 : 1;
}

static inline int getIntAttribute(XMLElement *root, const char *token, void *pValue)
{
    return (root->QueryIntAttribute(token, (int*)pValue) > 0) ? 0 : 1;
}


static inline int getHexDecValue(XMLElement *root, void *pValue, size_t size)
{
    int64_t scan;
    int rc;

    if (size > sizeof(scan))
        return -1;

    rc = sscanf(root->GetText(), "%lld", (int64_t *)&scan);
    if (rc <= 0) {
        rc = sscanf(root->GetText(), "#x%llX", (int64_t *)&scan);
        if (rc <= 0)
            return -1;
    }

    if (sizeof(scan) < sizeof(uint32_t) && (scan & (0xFFFFFFFFULL << (8 * size))))
        return -1;

    memcpy(pValue, &scan, size);
    
    return 1;
}

static inline int getHexDecValueElement(XMLElement *root, const char *token, void *pValue, size_t size)
{
    XMLElement *element;

    element = root->FirstChildElement(token);
    if (!element)
        return 0;

    return getHexDecValue(element, pValue, size);
}

static inline int getDoubleValue(XMLElement* root, void* pValue, size_t size)
{
    double scan;
    int rc;

    if (size > sizeof(scan))
        return -1;

    rc = sscanf(root->GetText(), "%lf", (double*)&scan);
    if (rc <= 0)
        return -1;

    memcpy(pValue, &scan, size);

    return 1;
}

static inline int getStringElement(XMLElement *root, const char *token, char **pString)
{
    XMLElement *element;
    int len;

    element = root->FirstChildElement(token);
    if (!element || element->GetText() == NULL || (len = strlen(element->GetText())) == 0)
        return 0;

    pString[0] = (char*)malloc(len + 1);
    if (pString[0] == NULL)
        return -1;

    if (element)
        strncpy(pString[0], element->GetText(), len);
    pString[0][len] = '\0';
    
    return 1;
}

static inline void __release_slave(_MyEcatSlaveSetting *slave)
{
    if (slave->Type == SLAVE_DIQ) {
        if (slave->MappingDO) free(slave->MappingDO);
        if (slave->MappingDI) free(slave->MappingDI);
    } else if (slave->Type == SLAVE_HID) {
        if (slave->MappingSerial) free(slave->MappingSerial);
        if (slave->MappingLcm) free(slave->MappingLcm);
        if (slave->MappingMpg) free(slave->MappingMpg);
        if (slave->MappingKeypad) free(slave->MappingKeypad);
        if (slave->MappingBuzzerPin) free(slave->MappingBuzzerPin);
    }  else if (slave->Type == SLAVE_MONITOR) {
        if (slave->MappingMicrophone) free(slave->MappingMicrophone);
        if (slave->MappingSpeaker) free(slave->MappingSpeaker);
        if (slave->MappingCounterPin) free(slave->MappingCounterPin);
        if (slave->MappingVoltagePin) free(slave->MappingVoltagePin);
    } else if (slave->Type == SLAVE_LCD) {
        if (slave->MappingLcd) free(slave->MappingLcd);
    } else if (slave->Type == SLAVE_MOTOR) {
        if (slave->MappingMachine) free(slave->MappingMachine);
        if (slave->MappingServo) free(slave->MappingServo);
        if (slave->MappingEncoder) free(slave->MappingEncoder);
    } else if (slave->Type == SLAVE_SENSOR) {
        if (slave->MappingEMSensor) free(slave->MappingEMSensor);
        if (slave->MappingForceSensor) free(slave->MappingForceSensor);
    } else if (slave->Type == SLAVE_AIQ) {
        if (slave->MappingAO) free(slave->MappingAO);
        if (slave->MappingAI) free(slave->MappingAI);
    } else if (slave->Type == SLAVE_CIQ) {
        if (slave->MappingDO) free(slave->MappingDO);
        if (slave->MappingDI) free(slave->MappingDI);
        if (slave->MappingAO) free(slave->MappingAO);
        if (slave->MappingAI) free(slave->MappingAI);
        if (slave->MappingSerial) free(slave->MappingSerial);
    }
    
    if (slave->ObjectName)
        free(slave->ObjectName);
    
    slave->ObjectName = NULL;
    slave->MappingDO = NULL;
    slave->MappingDI = NULL;
}

static inline void __release_master(_MyEcatSetting *master)
{
    if (master->ObjectName)
        free(master->ObjectName);
    if (master->ENIName)
        free(master->ENIName);
    master->ENIName = NULL;
}

static inline int __parse_diq_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    /* Digital Output. */
    setting->MaxDO = 0;
    element = root->FirstChildElement("DigitalOutput");
    while (element) {
        setting->MaxDO++;
        element = element->NextSiblingElement("DigitalOutput");
    }
    setting->MappingDO = (int *)malloc(sizeof(int) * setting->MaxDO);
    if (setting->MappingDO == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("DigitalOutput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingDO[i++], sizeof(*setting->MappingDO)) <= 0)
            return -1;
        element = element->NextSiblingElement("DigitalOutput");
    }

    /* Digital Input. */
    setting->MaxDI = 0;
    element = root->FirstChildElement("DigitalInput");
    while (element) {
        setting->MaxDI++;
        element = element->NextSiblingElement("DigitalInput");
    }
    setting->MappingDI = (int *)malloc(sizeof(int) * setting->MaxDI);
    if (setting->MappingDI == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("DigitalInput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingDI[i++], sizeof(*setting->MappingDI)) <= 0)
            return -1;
        element = element->NextSiblingElement("DigitalInput");
    }
    return 0;
}

static inline int __parse_lcd_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    /* Digital Output. */
    setting->MaxLcd = 0;
    element = root->FirstChildElement("Lcd24Number");
    while (element) {
        setting->MaxLcd++;
        element = element->NextSiblingElement("Lcd24Number");
    }
    setting->MappingLcd = (int *)malloc(sizeof(int) * setting->MaxLcd);
    if (setting->MappingLcd == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("Lcd24Number");
    while (element) {
        if (getHexDecValue(element, &setting->MappingLcd[i++], sizeof(*setting->MappingLcd)) <= 0)
            return -1;
        element = element->NextSiblingElement("Lcd24Number");
    }

    return 0;
}

static inline int __parse_hid_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    // Serial
    setting->MaxSerial = 0;
    element = root->FirstChildElement("SerialPortNumber");
    while (element) {
        setting->MaxSerial++;
        element = element->NextSiblingElement("SerialPortNumber");
    }
    setting->MappingSerial = (int *)malloc(sizeof(int) * setting->MaxSerial);
    if (setting->MappingSerial == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("SerialPortNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingSerial[i++], sizeof(*setting->MappingSerial)) <= 0)
            return -1;
        element = element->NextSiblingElement("SerialPortNumber");
    }
    
    // Lcm
    setting->MaxLcm = 0;
    element = root->FirstChildElement("LcmNumber");
    while (element) {
        setting->MaxLcm++;
        element = element->NextSiblingElement("LcmNumber");
    }
    setting->MappingLcm = (int *)malloc(sizeof(int) * setting->MaxLcm);
    if (setting->MappingLcm == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("LcmNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingLcm[i++], sizeof(*setting->MappingLcm)) <= 0)
            return -1;
        element = element->NextSiblingElement("LcmNumber");
    }
    
    // Mpg
    setting->MaxMpg = 0;
    element = root->FirstChildElement("MpgNumber");
    while (element) {
        setting->MaxMpg++;
        element = element->NextSiblingElement("MpgNumber");
    }
    setting->MappingMpg = (int *)malloc(sizeof(int) * setting->MaxMpg);
    if (setting->MappingMpg == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("MpgNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingMpg[i++], sizeof(*setting->MappingMpg)) <= 0)
            return -1;
        element = element->NextSiblingElement("MpgNumber");
    }
    
    // Keypad
    setting->MaxKeypad = 0;
    element = root->FirstChildElement("KeypadNumber");
    while (element) {
        setting->MaxKeypad++;
        element = element->NextSiblingElement("KeypadNumber");
    }
    setting->MappingKeypad = (int *)malloc(sizeof(int) * setting->MaxKeypad);
    if (setting->MappingKeypad == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("KeypadNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingKeypad[i++], sizeof(*setting->MappingKeypad)) <= 0)
            return -1;
        element = element->NextSiblingElement("KeypadNumber");
    }
    
    // Buzzer
    setting->MaxBuzzerPin = 0;
    element = root->FirstChildElement("BuzzerPinNumber");
    while (element) {
        setting->MaxBuzzerPin++;
        element = element->NextSiblingElement("BuzzerPinNumber");
    }
    setting->MappingBuzzerPin = (int *)malloc(sizeof(int) * setting->MaxBuzzerPin);
    if (setting->MappingBuzzerPin == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("BuzzerPinNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingBuzzerPin[i++], sizeof(*setting->MappingBuzzerPin)) <= 0)
            return -1;
        element = element->NextSiblingElement("BuzzerPinNumber");
    }

    return 0;
}

static inline int __parse_monitor_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    // Microphone
    setting->MaxMicrophone = 0;
    element = root->FirstChildElement("MicrophoneNumber");
    while (element) {
        setting->MaxMicrophone++;
        element = element->NextSiblingElement("MicrophoneNumber");
    }
    setting->MappingMicrophone = (int *)malloc(sizeof(int) * setting->MaxMicrophone);
    if (setting->MappingMicrophone == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("MicrophoneNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingMicrophone[i++], sizeof(*setting->MappingMicrophone)) <= 0)
            return -1;
        element = element->NextSiblingElement("MicrophoneNumber");
    }
    
    // Speaker
    setting->MaxSpeaker = 0;
    element = root->FirstChildElement("SpeakerNumber");
    while (element) {
        setting->MaxSpeaker++;
        element = element->NextSiblingElement("SpeakerNumber");
    }
    setting->MappingSpeaker = (int *)malloc(sizeof(int) * setting->MaxSpeaker);
    if (setting->MappingSpeaker == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("SpeakerNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingSpeaker[i++], sizeof(*setting->MappingSpeaker)) <= 0)
            return -1;
        element = element->NextSiblingElement("SpeakerNumber");
    }
    
    // Counter Pin
    setting->MaxCounterPin = 0;
    element = root->FirstChildElement("CounterPinNumber");
    while (element) {
        setting->MaxCounterPin++;
        element = element->NextSiblingElement("CounterPinNumber");
    }
    setting->MappingCounterPin = (int *)malloc(sizeof(int) * setting->MaxCounterPin);
    if (setting->MappingCounterPin == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("CounterPinNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingCounterPin[i++], sizeof(*setting->MappingCounterPin)) <= 0)
            return -1;
        element = element->NextSiblingElement("CounterPinNumber");
    }
    
    // Voltage Pin
    setting->MaxVoltagePin = 0;
    element = root->FirstChildElement("VoltagePinNumber");
    while (element) {
        setting->MaxVoltagePin++;
        element = element->NextSiblingElement("VoltagePinNumber");
    }
    setting->MappingVoltagePin = (int *)malloc(sizeof(int) * setting->MaxVoltagePin);
    if (setting->MappingVoltagePin == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("VoltagePinNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingVoltagePin[i++], sizeof(*setting->MappingVoltagePin)) <= 0)
            return -1;
        element = element->NextSiblingElement("VoltagePinNumber");
    }
    
    return 0;
}

static inline int __parse_motor_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    setting->MaxMachine = 0;
    element = root->FirstChildElement("MachineNumber");
    while (element) {
        setting->MaxMachine++;
        element = element->NextSiblingElement("MachineNumber");
    }
    setting->MappingMachine = (int *)malloc(sizeof(int) * setting->MaxMachine);
    if (setting->MappingMachine == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("MachineNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingMachine[i++], sizeof(*setting->MappingMachine)) <= 0)
            return -1;
        element = element->NextSiblingElement("MachineNumber");
    }
    
    setting->MaxServo = 0;
    element = root->FirstChildElement("ServoNumber");
    while (element) {
        setting->MaxServo++;
        element = element->NextSiblingElement("ServoNumber");
    }
    setting->MappingServo = (int *)malloc(sizeof(int) * setting->MaxServo);
    if (setting->MappingServo == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("ServoNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingServo[i++], sizeof(*setting->MappingServo)) <= 0)
            return -1;
        element = element->NextSiblingElement("ServoNumber");
    }
    
    setting->MaxEncoder = 0;
    element = root->FirstChildElement("EncoderNumber");
    while (element) {
        setting->MaxEncoder++;
        element = element->NextSiblingElement("EncoderNumber");
    }
    setting->MappingEncoder = (int *)malloc(sizeof(int) * setting->MaxEncoder);
    if (setting->MappingEncoder == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("EncoderNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingEncoder[i++], sizeof(*setting->MappingEncoder)) <= 0)
            return -1;
        element = element->NextSiblingElement("EncoderNumber");
    }
    
    return 0;
}

static inline int __parse_sensor_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    /* EM Sensor. */
    setting->MaxEMSensor = 0;
    element = root->FirstChildElement("EMSensorNumber");
    while (element) {
        setting->MaxEMSensor++;
        element = element->NextSiblingElement("EMSensorNumber");
    }
    setting->MappingEMSensor = (int *)malloc(sizeof(int) * setting->MaxEMSensor);
    if (setting->MappingEMSensor == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("EMSensorNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingEMSensor[i++], sizeof(*setting->MappingEMSensor)) <= 0)
            return -1;
        element = element->NextSiblingElement("EMSensorNumber");
    }
    
    /* Force Sensor. */
    setting->MaxForceSensor = 0;
    element = root->FirstChildElement("ForceSensorNumber");
    while (element) {
        setting->MaxForceSensor++;
        element = element->NextSiblingElement("ForceSensorNumber");
    }
    setting->MappingForceSensor = (int *)malloc(sizeof(int) * setting->MaxForceSensor);
    if (setting->MappingForceSensor == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("ForceSensorNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingForceSensor[i++], sizeof(*setting->MappingForceSensor)) <= 0)
            return -1;
        element = element->NextSiblingElement("ForceSensorNumber");
    }

    return 0;
}

static inline int __parse_aiq_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    /* Digital Output. */
    setting->MaxAO = 0;
    element = root->FirstChildElement("AnalogOutput");
    while (element) {
        setting->MaxAO++;
        element = element->NextSiblingElement("AnalogOutput");
    }
    setting->MappingAO = (int *)malloc(sizeof(int) * setting->MaxAO);
    if (setting->MappingAO == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("AnalogOutput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingAO[i++], sizeof(*setting->MappingAO)) <= 0)
            return -1;
        element = element->NextSiblingElement("AnalogOutput");
    }

    /* Digital Input. */
    setting->MaxAI = 0;
    element = root->FirstChildElement("AnalogInput");
    while (element) {
        setting->MaxAI++;
        element = element->NextSiblingElement("AnalogInput");
    }
    setting->MappingAI = (int *)malloc(sizeof(int) * setting->MaxAI);
    if (setting->MappingAI == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("AnalogInput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingAI[i++], sizeof(*setting->MappingAI)) <= 0)
            return -1;
        element = element->NextSiblingElement("AnalogInput");
    }
    return 0;
}

static inline int __parse_power_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    /* VP */
    setting->MaxVP = 0;
    element = root->FirstChildElement("VPNumber");
    while (element) {
        setting->MaxVP++;
        element = element->NextSiblingElement("VPNumber");
    }
    setting->MappingVP = (int *)malloc(sizeof(int) * setting->MaxVP);
    if (setting->MappingVP == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("VPNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingVP[i++], sizeof(*setting->MappingVP)) <= 0)
            return -1;
        element = element->NextSiblingElement("VPNumber");
    }

    /* VS */
    setting->MaxVS = 0;
    element = root->FirstChildElement("VSNumber");
    while (element) {
        setting->MaxVS++;
        element = element->NextSiblingElement("VSNumber");
    }
    setting->MappingVS = (int *)malloc(sizeof(int) * setting->MaxVS);
    if (setting->MappingVS == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("VSNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingVS[i++], sizeof(*setting->MappingVS)) <= 0)
            return -1;
        element = element->NextSiblingElement("VSNumber");
    }
    return 0;
}

static inline int __parse_ciq_mapping(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    int i;

    /* Digital Output. */
    setting->MaxDO = 0;
    element = root->FirstChildElement("DigitalOutput");
    while (element) {
        setting->MaxDO++;
        element = element->NextSiblingElement("DigitalOutput");
    }
    setting->MappingDO = (int *)malloc(sizeof(int) * setting->MaxDO);
    if (setting->MappingDO == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("DigitalOutput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingDO[i++], sizeof(*setting->MappingDO)) <= 0)
            return -1;
        element = element->NextSiblingElement("DigitalOutput");
    }

    /* Digital Input. */
    setting->MaxDI = 0;
    element = root->FirstChildElement("DigitalInput");
    while (element) {
        setting->MaxDI++;
        element = element->NextSiblingElement("DigitalInput");
    }
    setting->MappingDI = (int *)malloc(sizeof(int) * setting->MaxDI);
    if (setting->MappingDI == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("DigitalInput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingDI[i++], sizeof(*setting->MappingDI)) <= 0)
            return -1;
        element = element->NextSiblingElement("DigitalInput");
    }
    
    /* Analog Output. */
    setting->MaxAO = 0;
    element = root->FirstChildElement("AnalogOutput");
    while (element) {
        setting->MaxAO++;
        element = element->NextSiblingElement("AnalogOutput");
    }
    setting->MappingAO = (int *)malloc(sizeof(int) * setting->MaxAO);
    if (setting->MappingAO == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("AnalogOutput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingAO[i++], sizeof(*setting->MappingAO)) <= 0)
            return -1;
        element = element->NextSiblingElement("AnalogOutput");
    }

    /* Analog Input. */
    setting->MaxAI = 0;
    element = root->FirstChildElement("AnalogInput");
    while (element) {
        setting->MaxAI++;
        element = element->NextSiblingElement("AnalogInput");
    }
    setting->MappingAI = (int *)malloc(sizeof(int) * setting->MaxAI);
    if (setting->MappingAI == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("AnalogInput");
    while (element) {
        if (getHexDecValue(element, &setting->MappingAI[i++], sizeof(*setting->MappingAI)) <= 0)
            return -1;
        element = element->NextSiblingElement("AnalogInput");
    }
    
    // Serial
    setting->MaxSerial = 0;
    element = root->FirstChildElement("SerialPortNumber");
    while (element) {
        setting->MaxSerial++;
        element = element->NextSiblingElement("SerialPortNumber");
    }
    setting->MappingSerial = (int *)malloc(sizeof(int) * setting->MaxSerial);
    if (setting->MappingSerial == NULL)
        return -1;
    i = 0;
    element = root->FirstChildElement("SerialPortNumber");
    while (element) {
        if (getHexDecValue(element, &setting->MappingSerial[i++], sizeof(*setting->MappingSerial)) <= 0)
            return -1;
        element = element->NextSiblingElement("SerialPortNumber");
    }
    
    return 0;
}

static inline int __parse_slave(XMLElement *root, _MyEcatSlaveSetting *setting)
{
    XMLElement *element;
    if (getStringElement(root, "ObjectName", &setting->ObjectName) <= 0)
        return -1;
    if (getHexDecValueElement(root, "VendorId", &setting->VendorId, sizeof(setting->VendorId)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "ProductCode", &setting->ProductCode, sizeof(setting->ProductCode)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "AliasAddress", &setting->AliasId, sizeof(setting->AliasId)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "HaveMCU", &setting->haveMCU, sizeof(setting->haveMCU)) <= 0)
        return -1;
    
    getHexDecValueElement(root, "EoE", &setting->EoE, sizeof(setting->EoE));
    getStringElement(root, "EoEMAC", &setting->EoEMAC);
    getStringElement(root, "EoEIP", &setting->EoEIP);
    getStringElement(root, "EoESubnetIP", &setting->EoESubnetIP);
    getStringElement(root, "EoEGatewayIP", &setting->EoEGatewayIP);
    getStringElement(root, "EoEDNSIP", &setting->EoEDNSIP);
    
    getHexDecValueElement(root, "Type", &setting->Type, sizeof(setting->Type));
    
    element = root->FirstChildElement("Mapping");
    if (element == NULL) {
        return -1; // we don't determine it , because it may be one unsopport device
    }
    
    if (setting->Type == SLAVE_HID) {
        if (element && __parse_hid_mapping(element, setting) < 0)
            return -1;
    } else if (setting->Type == SLAVE_LCD) {
        if (element && __parse_lcd_mapping(element, setting) < 0)
            return -1;
    } else if (setting->Type == SLAVE_MONITOR) {
        if (element && __parse_monitor_mapping(element, setting) < 0)
            return -1;
    } else if (setting->Type == SLAVE_MOTOR) {
        if (element && __parse_motor_mapping(element, setting) < 0)
            return -1;
        
        XMLElement* cia402Element = root->FirstChildElement("CiA402Settings");
        
        if (cia402Element != NULL) { // OLD version cfg.eva
            XMLElement* e;
            int data, MaxServos;
            double data2;
            CiA402Data* cia402;

            setting->PrivateData = cia402 = (CiA402Data*)malloc(sizeof(CiA402Data));
            
            if ((setting->VendorId == 0x00000B07 && setting->ProductCode == 0x00001003) ||
                (setting->VendorId == 0x000002BE && setting->ProductCode == 0x000013AF))
                MaxServos = 1; // special case, it only has ONE CiA402 parameter for NPM-AD1441A4
            else
                MaxServos = setting->MaxServo;
            
            if (MaxServos > 0) {
                MaxServos--;
                if (getHexDecValueElement(cia402Element, "PPR1", &data, sizeof(int)) > 0)
                    cia402->cia402_PPR[0] = data;
                if (getHexDecValueElement(cia402Element, "HomingMode1", &data, sizeof(int)) > 0)
                    cia402->cia402_homingMode[0] = data;
                e = cia402Element->FirstChildElement("HomingVelocity1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_homing_v[0] = data2;
                e = cia402Element->FirstChildElement("HomingAcc1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_homing_acc[0] = data2;
                e = cia402Element->FirstChildElement("MaxVelocity1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_v[0] = data2;
                e = cia402Element->FirstChildElement("MaxAcc1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_acc[0] = data2;
                e = cia402Element->FirstChildElement("MaxDec1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_dec[0] = data2;
                e = cia402Element->FirstChildElement("DefaultVelocity1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_default_v[0] = data2;
                e = cia402Element->FirstChildElement("DefaultAcc1");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_default_acc[0] = data2;
            }
            if (MaxServos > 0) {
                MaxServos--;
                if (getHexDecValueElement(cia402Element, "PPR2", &data, sizeof(int)) > 0)
                    cia402->cia402_PPR[1] = data;
                if (getHexDecValueElement(cia402Element, "HomingMode2", &data, sizeof(int)) > 0)
                    cia402->cia402_homingMode[1] = data;
                e = cia402Element->FirstChildElement("HomingVelocity2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_homing_v[1] = data2;
                e = cia402Element->FirstChildElement("HomingAcc2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_homing_acc[1] = data2;
                e = cia402Element->FirstChildElement("MaxVelocity2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_v[1] = data2;
                e = cia402Element->FirstChildElement("MaxAcc2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_acc[1] = data2;
                e = cia402Element->FirstChildElement("MaxDec2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_dec[1] = data2;
                e = cia402Element->FirstChildElement("DefaultVelocity2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_default_v[1] = data2;
                e = cia402Element->FirstChildElement("DefaultAcc2");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_default_acc[1] = data2;
            }
            if (MaxServos > 0) {
                MaxServos--;
                if (getHexDecValueElement(cia402Element, "PPR3", &data, sizeof(int)) > 0)
                    cia402->cia402_PPR[2] = data;
                if (getHexDecValueElement(cia402Element, "HomingMode3", &data, sizeof(int)) > 0)
                    cia402->cia402_homingMode[2] = data;
                e = cia402Element->FirstChildElement("HomingVelocity3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_homing_v[2] = data2;
                e = cia402Element->FirstChildElement("HomingAcc3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_homing_acc[2] = data2;
                e = cia402Element->FirstChildElement("MaxVelocity3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_v[2] = data2;
                e = cia402Element->FirstChildElement("MaxAcc3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_acc[2] = data2;
                e = cia402Element->FirstChildElement("MaxDec3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_max_dec[2] = data2;
                e = cia402Element->FirstChildElement("DefaultVelocity3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_default_v[2] = data2;
                e = cia402Element->FirstChildElement("DefaultAcc3");
                if (e && getDoubleValue(e, &data2, sizeof(double)) > 0)
                    cia402->cia402_default_acc[2] = data2;
            }
        } else
            setting->PrivateData = NULL;
        
    } else if (setting->Type == SLAVE_SENSOR) {
        if (element && __parse_sensor_mapping(element, setting) < 0)
            return -1;
    } else if (setting->Type == SLAVE_AIQ) {
        if (element && __parse_aiq_mapping(element, setting) < 0)
            return -1;
    } else if (setting->Type == SLAVE_CIQ) {
        if (element && __parse_ciq_mapping(element, setting) < 0)
            return -1;
    } else if (setting->Type == SLAVE_ACP) {
        if (element && __parse_power_mapping(element, setting) < 0)
            return -1;
    } else {
        setting->Type == SLAVE_DIQ;
        if (element && __parse_diq_mapping(element, setting) < 0)
            return -1;
    }
    
    return 0;
}

static inline int __parse_master(XMLElement *root, _MyEcatSetting *setting)
{
    setting->Redundant = false;
    setting->IgnoreOverride = true;
    setting->DcMode = 0;
    setting->SyncSafeOP = false;
    setting->AutoRestart = false;
    if (getBoolAttribute(root, "Redundant", &setting->Redundant) < 0)
        return -1;
    if (getBoolAttribute(root, "IgnoreOverride", &setting->IgnoreOverride) < 0)
        return -1;
    if (getIntAttribute(root, "DcMode", &setting->DcMode) < 0)
        return -1;
    if (getBoolAttribute(root, "SyncSafeOP", &setting->SyncSafeOP) < 0)
        return -1;
    if (getBoolAttribute(root, "AutoRestart", &setting->AutoRestart) < 0)
        return -1;  
    if (getHexDecValueElement(root, "CycleTime", &setting->CycleTime, sizeof(setting->CycleTime)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxDigitalPins", &setting->MaxDigitalPins, sizeof(setting->MaxDigitalPins)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxLcds", &setting->MaxLcds, sizeof(setting->MaxLcds)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxSerials", &setting->MaxSerials, sizeof(setting->MaxSerials)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxLcms", &setting->MaxLcms, sizeof(setting->MaxLcms)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxMpgs", &setting->MaxMpgs, sizeof(setting->MaxMpgs)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxBuzzerPins", &setting->MaxBuzzerPins, sizeof(setting->MaxBuzzerPins)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxKeypads", &setting->MaxKeypads, sizeof(setting->MaxKeypads)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxIntegerDataPins", &setting->MaxIntegerDataPins, sizeof(setting->MaxIntegerDataPins)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxMicrophones", &setting->MaxMicrophones, sizeof(setting->MaxMicrophones)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxSpeakers", &setting->MaxSpeakers, sizeof(setting->MaxSpeakers)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxDecimalDataPins", &setting->MaxDecimalDataPins, sizeof(setting->MaxDecimalDataPins)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxMachines", &setting->MaxMachines, sizeof(setting->MaxMachines)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxServos", &setting->MaxServos, sizeof(setting->MaxServos)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxEncoders", &setting->MaxEncoders, sizeof(setting->MaxEncoders)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxEMSensors", &setting->MaxEMSensors, sizeof(setting->MaxEMSensors)) <= 0)
        return -1;
    if (getHexDecValueElement(root, "MaxForceSensors", &setting->MaxForceSensors, sizeof(setting->MaxForceSensors)) <= 0)
        return -1;
    if (getStringElement(root, "ObjectName", &setting->ObjectName) < 0)
        return -1;
    if (getStringElement(root, "ENIName", &setting->ENIName) < 0)
        return -1;
    
    getHexDecValueElement(root, "EoE", &setting->EoE, sizeof(setting->EoE));
    getStringElement(root, "EoEMAC", &setting->EoEMAC);
    getStringElement(root, "EoEIP", &setting->EoEIP);
    getStringElement(root, "EoESubnetIP", &setting->EoESubnetIP);
    getStringElement(root, "EoEGatewayIP", &setting->EoEGatewayIP);
    getStringElement(root, "EoEDNSIP", &setting->EoEDNSIP);
    getHexDecValueElement(root, "EoELanInclude", &setting->lanToEoE, sizeof(setting->lanToEoE));
    getHexDecValueElement(root, "EoESerialTAP", &setting->serialTAPToEoE, sizeof(setting->serialTAPToEoE));
    
    return 0;
}

static inline _MyEcatSetting *requestEVA()
{
    _MyEcatSetting *setting;
    XMLDocument xml;
    XMLError error;
    XMLElement *root, *element;
    uint16_t SlaveCount = 0;
    int i = 0;
    
    if (userInternalResourcePath != NULL)
        sprintf(evaPath, "%smyeccfg\\", userInternalResourcePath);
    else
        sprintf(evaPath, "B:\\resource\\myeccfg\\");
    strcat(evaPath, "cfg.eva");
    
    error = xml.LoadFile(evaPath);
    if(error != XML_SUCCESS) {
        printf("ERROR: XMLError = %d\n", error);
        return NULL;
    }
    
    root = xml.RootElement();
    if (strcmp(root->Name(), "EtherCATVirtualArduino")) {
        printf("ERROR: No EtherCATVirtualArduino.\n");
        return NULL;
    }

    element = root->FirstChildElement("Slave");
    while (element) {
        SlaveCount++;
        element = element->NextSiblingElement();
    }
    if (SlaveCount == 0) {
        printf("ERROR: No Slave.\n");
        return NULL;
    }

    element = root->FirstChildElement("Master");
    if (element == NULL) {
        printf("ERROR: No Master.\n");
        return NULL;
    }

    setting = (_MyEcatSetting *)malloc(sizeof(*setting) + SlaveCount * sizeof(_MyEcatSlaveSetting));
    if (setting == NULL) {
        printf("ERROR: Allocate _MyEcatSetting structure failed.\n");
        return NULL;
    }
    memset(setting, 0, sizeof(*setting) + SlaveCount * sizeof(_MyEcatSlaveSetting));
    setting->Slave = (_MyEcatSlaveSetting *)(setting + 1);
    setting->SlaveCount = SlaveCount;

    if (__parse_master(element, setting) < 0) {
        printf("ERROR: Parse Master failed.\n");
        return NULL;
    }

    element = root->FirstChildElement("Slave");
    while (element) {
        if (__parse_slave(element, &setting->Slave[i++]) < 0) {
            /*
            while (i-- >= 0) {
                __release_slave(&setting->Slave[i]);
            }
            */
        }
        element = element->NextSiblingElement();
    }

    return setting;
}

static inline void releaseEVA(_MyEcatSetting *setting)
{
    for (int i = 0; i < setting->SlaveCount; i++)
        __release_slave(&setting->Slave[i]);
    __release_master(setting);
    free(setting);
}

#include "queue.h"
static Queue *EventQueue = NULL;
static bool enableCheckCBError = true;
void ErrorCallback(uint32_t errorcode)
{
    uint8_t buf[16];
    *((uint32_t *)buf) = errorcode | (1 << 31);
    EcatMaster.getErrorCallbackData(&buf[4], 12);
    if (!QueueFull(EventQueue))
        PushBufQueue(EventQueue, buf);
}


void debug(bool d) {
    if (d) {
        enableCheckCBError = true;
    }
    else {
        enableCheckCBError = false;
    }
}

#define ATTACH_ID(alias, idx)   ((alias > 0) ? alias : idx)
#define ATTACH_MODE(alias)      ((alias > 0) ? ECAT_ALIAS_ADDRESS : ECAT_SLAVE_NO)

EthercatDevice_QECR11MP3S Slave0;
#define NUM_SLAVE (1)
EthercatMaster EcatMaster;
MyEVA EVA;

MyVirtualCNC VirtualCNC1;
MyVirtualCNC VirtualCNC2;
MyVirtualCNC VirtualCNC3;
MyVirtualCNC VirtualCNC4;
MyVirtualServo VirtualServo1;
MyVirtualServo VirtualServo2;
MyVirtualServo VirtualServo3;
MyVirtualServo VirtualServo4;
MyVirtualServo VirtualServo5;
MyVirtualServo VirtualServo6;
MyVirtualEncoder VirtualEncoder1;
MyVirtualEncoder VirtualEncoder2;
MyVirtualEncoder VirtualEncoder3;
MyVirtualEncoder VirtualEncoder4;
MyVirtualEncoder VirtualEncoder5;
MyVirtualEncoder VirtualEncoder6;
void _task_handler();
static _HelperTask* _taskRTC = NULL;
double *recoredUs;
double *recoredUp;
double *recoredIs;
double *recoredIp;
double *recoredTemp;

typedef struct myecat_portpinmap {
    void* Object;
    int ObjectType;
    int subType;
    int Port;
    uint32_t Pin;
    unsigned Out : 1;
} _MyEcatPortPinMap;
_MyEcatPortPinMap* DIO = NULL;
_MyEcatPortPinMap* BUZZER = NULL;
_MyEcatPortPinMap* INTEGER = NULL;
_MyEcatPortPinMap* DECIMAL = NULL;
_MyEcatSetting* Setting = NULL;

typedef struct deviceName {
    unsigned long pid;
    const char* name;
} DEVICEIFO;

DEVICEIFO devices[] = {
    {0x0086D0D4, "QEC-R11D0FS"},
    {0x0086D305, "QEC-R11D0FH"},
    {0x0086D30A, "QEC-R00D0FH"},
    {0x0086D0D2, "QEC-R11DF0D"},
    {0x0086D306, "QEC-R11DF0H"},
    {0x0086D30E, "QEC-R11DF0S"},
    {0x0086D30B, "QEC-R00DF0H"},
    {0x0086D30D, "QEC-R00DF0S"},
    {0x0086D303, "QEC-R00D0FS"},
    {0x0086D300, "QEC-R00DF0D"},
    {0x0086D0D5, "QEC-R11D88S"},
    {0x0086D301, "QEC-R00D88D"},
    {0x0086D307, "QEC-R11D88D"},
    {0x0086D308, "QEC-R11D88H"},
    {0x0086D309, "QEC-R00D88S"},
    {0x0086D30F, "QEC-R00D88H"},
    {0x0086D304, "QEC-R00DC4D"},
    {0x0086D302, "QEC-R00D4CD"},
    {0x0086D404, "QEC-R00HU1S"},
    {0x0086D405, "QEC-R11HU1S"},
    {0x0086D400, "QEC-R00HU5S"},
    {0x0086D401, "QEC-R00HU9S"},
    {0x0086D402, "QEC-R11HU9S"},
    {0x0086D406, "QEC-R00HU8S"},
    {0x0086D403, "QEC-R11HU8S"},
    {0x0086D100, "QEC-R00UN01"},
    {0x0086D103, "QEC-R11UN01"},
    {0x0086D0D6, "QEC-R11MP3S"},
    {0x0086D0D9, "QEC-R00MP3S"},
    {0x0086D0E8, "QEC-R11MV6S"},
    {0x0086D500, "QEC-R11MC8S"},
    {0x0086D501, "QEC-R11MC1S"},
    {0x0086D502, "QEC-R11MC4S"},
    {0x00860102, "QEC-T120"},
    {0x00860103, "QEC-T600"},
    {0x000085FB, "QEC-R11JT2S"},
    {0x000085FF, "QEC-R11JT3S"},
    {0x0086D320, "QEC-R11DT0L"},
    {0x0086D700, "QEC-R11DT0H"},
    {0x0086D324, "QEC-R11D0TL"},
    {0x0086D800, "QEC-R11D0TH"},
    {0x0086D323, "QEC-R00DT0L"},
    {0x0086D701, "QEC-R00DT0H"},
    {0x0086D327, "QEC-R00D0TL"},
    {0x0086D801, "QEC-R00D0TH"},
    {0x0086D600, "QEC-R11VM8S"},
    {0x0086D601, "QEC-R11VM6S"},
    {0x0086D602, "QEC-R11VM4S"},
    {0x0086D603, "QEC-R11VM2S"},
    {0x0086D604, "QEC-R00VM8S"},
    {0x0086D605, "QEC-R00VM6S"},
    {0x0086D606, "QEC-R00VM4S"},
    {0x0086D607, "QEC-R00VM2S"},
    {0x0086D0E2, "QEC-R11MV3S"},
    {0x0086D0E4, "QEC-R11MV3S"},
    {0x0086D0E5, "QEC-R00MV3S"},
    {0x0086D7FF, "QEC-R11EM1S"},
    {0x00860100, "QEC-Force"},
    {0x0086D880, "QEC-R11A44S"},
    {0x0086D881, "QEC-R11A40S"},
    {0x0086D882, "QEC-R11A04S"},
    {0x0086D883, "QEC-R00A44S"},
    {0x0086D900, "QEC-R00CFFG"},
    {0x0086D903, "QEC-R11CFFG"},
    {0x0086D914, "QEC-R00CFFU"},
    {0x0086D917, "QEC-R11CFFU"},
    {0x0086D918, "QEC-R00CFFL"},
    {0x0086D91B, "QEC-R11CFFL"},
    {0x0086D91C, "QEC-R11CT0U"},
    {0x0086D91D, "QEC-R00CT0U"},
    {0x0086D91E, "QEC-R11C0TU"},
    {0x0086D91F, "QEC-R00C0TU"},
    {0x0086D983, "QEC-R11ACPS"},
    {0x0086D987, "QEC-R11ACSS"},
    {0x0086D311, "QEC-R00DF0K"},
    {0x0086D313, "QEC-R00D0FK"},
    {0x0086D315, "QEC-R00D88K"},
    {0x0086D310, "QEC-R11DF0K"},
    {0x0086D312, "QEC-R11D0FK"},
    {0x0086D314, "QEC-R11D88K"},
    {0x00860104, "QEC-L360"}
};

char UDName[] = "Unknown Device";
const char* getMachineName(int aliasAddress) {
    int _size = sizeof(devices) / sizeof(DEVICEIFO);

    if (aliasAddress == -1) return getBoardName();
    if (Setting == NULL) return UDName;

    for (int i = 0; i < NUM_SLAVE; i++) {
        if (aliasAddress == Setting->Slave[i].AliasId) {
            for (int j = 0; j < _size; j++)
                if (devices[j].pid == Setting->Slave[i].ProductCode) return devices[j].name;
        }
    }

    return UDName;
}

void printErrorMessage(int errorCode) {
    char buf[256];
    EcatMaster.getErrorMessage(errorCode, buf, sizeof(buf));
    Serial.print("Error: ");
    Serial.println(buf);
}

void printEventMessage(int eventCode) {
    char buf[256];
    EcatMaster.getEventMessage(eventCode, buf, sizeof(buf));
    Serial.print("Event: ");
    Serial.println(buf);
}

static double* realCurrentIs = NULL;
static double* realCurrentIp = NULL;
static double* showCurrentIs = NULL;
static double* showCurrentIp = NULL;
static void recalculateCurrent(_MyEcatSetting * setting, int idx, double Ip, double Is) {
    static bool prepareIpRealData = true;
    static bool prepareIsRealData = true;

    if (realCurrentIp == NULL || realCurrentIs == NULL) return;

    realCurrentIs[idx] = Is;
    realCurrentIp[idx] = Ip;

    for (int i = 0; i < NUM_SLAVE; i++) {
        if (realCurrentIs[i] == -1)
            break;

        if (i == (NUM_SLAVE - 1))
            prepareIsRealData = false;
    }

    if (!prepareIsRealData) {
        for (int i = 0, j = 0; i < NUM_SLAVE; ) {
            showCurrentIs[i] = realCurrentIs[i]; // update from real to show array
            for (j = i + 1; (j < NUM_SLAVE) && (!setting->Slave[j].haveMCU); j++);
            if (j < NUM_SLAVE) {
                if (strstr(getMachineName(setting->Slave[i].AliasId), "QEC-R11") != NULL && strstr(getMachineName(setting->Slave[j].AliasId), "QEC-R11") != NULL) // I am red-head LAN and next also is red-head LAN
                    showCurrentIs[i] -= realCurrentIs[j];

                if (showCurrentIs[i] < 0.0) showCurrentIs[i] = 0.0;
            }
            setting->Slave[i].Is = showCurrentIs[i];
            realCurrentIs[i] = -1;
            i = j;
        }
        prepareIsRealData = true;
    }

    if (prepareIpRealData) {
        for (int i = 0; i < NUM_SLAVE; i++) {
            if (realCurrentIp[i] == -1)
                break;

            if (i == (NUM_SLAVE - 1))
                prepareIpRealData = false;
        }
    }

    if (!prepareIpRealData) {
        for (int i = 0, j = 0; i < NUM_SLAVE; ) {
            showCurrentIp[i] = realCurrentIp[i]; // update from real to show array
            for (j = i + 1; (j < NUM_SLAVE) && (!setting->Slave[j].haveMCU); j++);
            if (j < NUM_SLAVE) {
                if (strstr(getMachineName(setting->Slave[i].AliasId), "QEC-R11") != NULL && strstr(getMachineName(setting->Slave[j].AliasId), "QEC-R11") != NULL) // I am red-head LAN and next also is red-head LAN
                    showCurrentIp[i] -= realCurrentIp[j];

                if (showCurrentIp[i] < 0.0) showCurrentIp[i] = 0.0;
            }
            setting->Slave[i].Ip = showCurrentIp[i];
            realCurrentIp[i] = -1;
            i = j;
        }
        prepareIpRealData = true;
    }
}

static bool masterIsRedHead(void) {
    static FILE* _myfp = NULL;
    static bool once = false;

    if (once) {
        if (_myfp != NULL)
            return true; // don't open file again
        else
            return false;
    }

    FILE* fp = fopen("A:/redhead.v86", "r");
    once = true;
    if (fp == NULL) return false; // no this file, it is Black Head
    _myfp = fp;
    fclose(fp);

    return true;
}

double myIS[NUM_SLAVE] = {0.0};
double myIP[NUM_SLAVE] = {0.0};
static double _master_Ip = -1.0, _master_Is = -1.0;
static void refreshIsIp(_MyEcatSetting * setting) {
    double vs, sp, is, ip, temp;

    if (setting == NULL) return;

    if (NUM_SLAVE == 0) {
        _master_Ip = peripheralPowerCurrent(); 
        _master_Is = systemPowerCurrent(); 
        return;
    }

    for (int i = 0; i < NUM_SLAVE; i++) {
        if (!setting->Slave[i].haveMCU) {
            is = 0.0; ip = 0.0;
        } else {
            is = myIS[i];
            ip = myIP[i];
        }
        if (i == 0) {
            if (masterIsRedHead() && strstr(getMachineName(setting->Slave[0].AliasId), "QEC-R11") != NULL) {
                _master_Ip = peripheralPowerCurrent() - ip; 
                _master_Is = systemPowerCurrent() - is; 
                if (_master_Ip < 0) _master_Ip = 0.0; 
                if (_master_Is < 0) _master_Is = 0.0; 
            } else {
                _master_Ip = peripheralPowerCurrent();
                _master_Is = systemPowerCurrent();
            }
        }

        recalculateCurrent(setting, i, ip, is);
    }
}

void (*_userCallback)(void) = NULL;
void EthercatCallback() __attribute__((weak));
void EthercatCallback() { };
extern bool isRun();
void _CyclicCallback(void) {
    if (isRun()) {
        if (_userCallback)
            _userCallback();
        else
            EthercatCallback();
    }
}


MyEVA::MyEVA() {}
int findObjectOrderN(void* src, const void** objArray) {
    for (int i = 0; i < NUM_SLAVE; i++) {
        if (src == objArray[i]) {
            return i;
        }
    }
}

void qecm02_stop() {
}

void qecm02_start() {
}

const void *ObjectPointer[NUM_SLAVE] = {&Slave0};
MyVirtualSerial* _VA_SERIAL[256] = {NULL};
MyVirtualMpg* _VA_MPG[64] = {NULL};
MyVirtualLcm* _VA_LCM[64] = {NULL};
MyVirtualKeypad* _VA_KEYPAD[64] = {NULL};
MyVirtualLCD* _VA_LCD[64] = {NULL};
MyVirtualSpeaker* _VA_SPK[64] = {NULL};
MyVirtualMicrophone* _VA_MIC[64] = {NULL};
MyVirtualCNC* _VA_CNC[32] = {NULL};
MyVirtualServo* _VA_SERVO[256] = {NULL};
MyVirtualEncoder* _VA_ENC[128] = {NULL};
MyVirtualEMSensor* _VA_EMSENSOR[64] = {NULL};
MyVirtualForceSensor* _VA_FORCESENSOR[64] = {NULL};

int _VA_SERIAL_SIZE = 0;
int _VA_MPG_SIZE = 0;
int _VA_LCM_SIZE = 0;
int _VA_KEYPAD_SIZE = 0;
int _VA_LCD_SIZE = 0;
int _VA_SPK_SIZE = 0;
int _VA_MIC_SIZE = 0;
int _VA_CNC_SIZE = 0;
int _VA_SERVO_SIZE = 0;
int _VA_ENC_SIZE = 0;
int _VA_EMSENSOR_SIZE = 0;
int _VA_FORCESENSOR_SIZE = 0;

_MyEcatSetting * setting;
_MyEcatPortPinMap *Dio;
_MyEcatPortPinMap *SerialMapping;
_MyEcatPortPinMap *MpgMapping;
_MyEcatPortPinMap *LcmMapping;
_MyEcatPortPinMap *BuzzerMapping;
_MyEcatPortPinMap *KeypadMapping;
_MyEcatPortPinMap *IntegerDataPinMapping;
_MyEcatPortPinMap *LcdMapping;
_MyEcatPortPinMap *MicrophoneMapping;
_MyEcatPortPinMap *SpeakerMapping;
_MyEcatPortPinMap *DecimalDataPinMapping;
_MyEcatPortPinMap *MachineMapping;
_MyEcatPortPinMap *ServoMapping;
_MyEcatPortPinMap *EncoderMapping;
_MyEcatPortPinMap *EMSensorMapping;
_MyEcatPortPinMap *ForceSensorMapping;

void* getVirtualObject(int type, int idx) {
    switch (type) {
    case 0:
        return Dio[idx].Object;
    case 1:
        return SerialMapping[idx].Object;
    case 2:
        return MpgMapping[idx].Object;
    case 3:
        return LcmMapping[idx].Object;
    case 4:
        return BuzzerMapping[idx].Object;
    case 5:
        return KeypadMapping[idx].Object;
    case 6:
        return IntegerDataPinMapping[idx].Object;
    case 7:
        return LcdMapping[idx].Object;
    case 8:
        return MicrophoneMapping[idx].Object;
    case 9:
        return SpeakerMapping[idx].Object;
    case 10:
        return DecimalDataPinMapping[idx].Object;
    case 11:
        return MachineMapping[idx].Object;
    case 12:
        return ServoMapping[idx].Object;
    case 13:
        return EncoderMapping[idx].Object;
    case 14:
        return EMSensorMapping[idx].Object;
    case 15:
        return ForceSensorMapping[idx].Object;
    default:
        return NULL;
    }

    return NULL;
}

int MyEVA::begin(void (*userCallback)(void), bool skipStart)
{
    const char *ObjectName[NUM_SLAVE] = {"Slave0"};
    _MyEcatSlaveSetting *mapping[NUM_SLAVE] = {NULL};
    EthercatMasterSettings myEcSetting;
    int rc, i, j, k;

    realCurrentIs = (double*)malloc(sizeof(double) * NUM_SLAVE);
    realCurrentIp = (double*)malloc(sizeof(double) * NUM_SLAVE);
    for (int i = 0; i < NUM_SLAVE; i++) {
        realCurrentIs[i] = -1;
        realCurrentIp[i] = -1;
    }
    showCurrentIs = (double*)malloc(sizeof(double) * NUM_SLAVE);
    showCurrentIp = (double*)malloc(sizeof(double) * NUM_SLAVE);
    
    recoredUs = (double*)calloc(NUM_SLAVE+1, sizeof(double));
    recoredUp = (double*)calloc(NUM_SLAVE+1, sizeof(double));
    recoredIs = (double*)calloc(NUM_SLAVE+1, sizeof(double));
    recoredIp = (double*)calloc(NUM_SLAVE+1, sizeof(double));
    recoredTemp = (double*)calloc(NUM_SLAVE+1, sizeof(double));
    
    setting = requestEVA();
    if (setting == NULL) {
        return EVAERR_NO_CONFIG_FILE;
    }

    for (i = 0; i < NUM_SLAVE; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (strcmp(setting->Slave[j].ObjectName, ObjectName[i]) == 0) {
                setting->Slave[j].PrivateObj = (void*)ObjectPointer[i];
                mapping[i] = &setting->Slave[j];
                break;
            }
        }
    }

    /* Allocate memory of digital pin mapping. */
    Dio = (_MyEcatPortPinMap*)malloc(setting->MaxDigitalPins * sizeof(*Dio));
    if (Dio == NULL) {
        releaseEVA(setting);
        return EVAERR_NO_ENOUGH_MEMORY;
    }
    memset(Dio, 0, setting->MaxDigitalPins * sizeof(*Dio));
    
    SerialMapping = (_MyEcatPortPinMap*)malloc((setting->MaxSerials + setting->MaxMpgs + setting->MaxLcms + setting->MaxKeypads + setting->MaxIntegerDataPins + setting->MaxLcds + setting->MaxDecimalDataPins + setting->MaxSpeakers + setting->MaxMicrophones + setting->MaxMachines + setting->MaxServos + setting->MaxEncoders + setting->MaxEMSensors + setting->MaxBuzzerPins + setting->MaxForceSensors) * sizeof(*SerialMapping));
    if (SerialMapping == NULL) {
        releaseEVA(setting);
        return EVAERR_NO_ENOUGH_MEMORY;
    }
    memset(SerialMapping, 0, (setting->MaxSerials + setting->MaxMpgs + setting->MaxLcms + setting->MaxKeypads + setting->MaxIntegerDataPins + setting->MaxLcds + setting->MaxDecimalDataPins + setting->MaxSpeakers + setting->MaxMicrophones + setting->MaxMachines + setting->MaxServos + setting->MaxEncoders + setting->MaxEMSensors + setting->MaxBuzzerPins + setting->MaxForceSensors) * sizeof(*SerialMapping));

    MpgMapping = (_MyEcatPortPinMap*)(SerialMapping + setting->MaxSerials);
    LcmMapping = (_MyEcatPortPinMap*)(MpgMapping + setting->MaxMpgs);
    KeypadMapping = (_MyEcatPortPinMap*)(LcmMapping + setting->MaxLcms);
    BuzzerMapping = (_MyEcatPortPinMap*)(KeypadMapping + setting->MaxKeypads);
    IntegerDataPinMapping = (_MyEcatPortPinMap*)(BuzzerMapping + setting->MaxBuzzerPins);
    DecimalDataPinMapping = (_MyEcatPortPinMap*)(IntegerDataPinMapping + setting->MaxIntegerDataPins);
    LcdMapping = (_MyEcatPortPinMap*)(DecimalDataPinMapping + setting->MaxDecimalDataPins);
    SpeakerMapping = (_MyEcatPortPinMap*)(LcdMapping + setting->MaxLcds);
    MicrophoneMapping = (_MyEcatPortPinMap*)(SpeakerMapping + setting->MaxSpeakers);
    MachineMapping = (_MyEcatPortPinMap*)(MicrophoneMapping + setting->MaxMicrophones);
    ServoMapping = (_MyEcatPortPinMap*)(MachineMapping + setting->MaxMachines);
    EncoderMapping = (_MyEcatPortPinMap*)(ServoMapping + setting->MaxServos);
    EMSensorMapping = (_MyEcatPortPinMap*)(EncoderMapping + setting->MaxEncoders);
    ForceSensorMapping = (_MyEcatPortPinMap*)(EMSensorMapping + setting->MaxEMSensors);

    for (i = 0; i < setting->MaxSerials; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_HID) {
                for (k = 0; k < setting->Slave[j].MaxSerial; k++) {
                    if (i == setting->Slave[j].MappingSerial[k]) {
                        SerialMapping[i].Object = setting->Slave[j].PrivateObj;
                        SerialMapping[i].ObjectType = setting->Slave[j].Type;
                        SerialMapping[i].Port = k;
                    }
                }
            }
        }
    }

    for (i = 0; i < setting->MaxMpgs; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_HID) {
                for (k = 0; k < setting->Slave[j].MaxMpg; k++) {
                    if (i == setting->Slave[j].MappingMpg[k]) {
                        MpgMapping[i].Object = setting->Slave[j].PrivateObj;
                        MpgMapping[i].ObjectType = setting->Slave[j].Type;
                        MpgMapping[i].Port = 0;
                    }
                }
            }
        }
    }

    for (i = 0; i < setting->MaxLcms; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_HID) {
                for (k = 0; k < setting->Slave[j].MaxLcm; k++) {
                    if (i == setting->Slave[j].MappingLcm[k]) {
                        LcmMapping[i].Object = setting->Slave[j].PrivateObj;
                        LcmMapping[i].ObjectType = setting->Slave[j].Type;
                        LcmMapping[i].Port = 0;
                    }
                }
            }
        }
    }

    for (i = 0; i < setting->MaxKeypads; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_HID) {
                for (k = 0; k < setting->Slave[j].MaxKeypad; k++) {
                    if (i == setting->Slave[j].MappingKeypad[k]) {
                        KeypadMapping[i].Object = setting->Slave[j].PrivateObj;
                        KeypadMapping[i].ObjectType = setting->Slave[j].Type;
                        KeypadMapping[i].Port = 0;
                    }
                }
            }
        }
    }

    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_HID) {
            for (j = 0; j < setting->Slave[i].MaxBuzzerPin; j++) {
                k = setting->Slave[i].MappingBuzzerPin[j];
                if (k >= 0 && (uint32_t)k < setting->MaxBuzzerPins) {
                    BuzzerMapping[k].Object = setting->Slave[i].PrivateObj;
                    BuzzerMapping[k].ObjectType = setting->Slave[i].Type;
                    BuzzerMapping[k].Port = 0;
                }
            }
        }
    }
    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_MONITOR) {
            for (j = 0; j < setting->Slave[i].MaxCounterPin; j++) {
                k = setting->Slave[i].MappingCounterPin[j];
                if (k >= 0 && (uint32_t)k < setting->MaxIntegerDataPins) {
                    IntegerDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                    IntegerDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                    IntegerDataPinMapping[k].subType = FS_COUNTER;
                    IntegerDataPinMapping[k].Port = j;
                }
            }
        }
    }
    for (i = 0; i < setting->MaxLcds; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_LCD) {
                for (k = 0; k < setting->Slave[j].MaxLcd; k++) {
                    if (i == setting->Slave[j].MappingLcd[k]) {
                        LcdMapping[i].Object = setting->Slave[j].PrivateObj;
                        LcdMapping[i].ObjectType = setting->Slave[j].Type;
                        LcdMapping[i].Port = 0;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->MaxSpeakers; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_MONITOR) {
                for (k = 0; k < setting->Slave[j].MaxSpeaker; k++) {
                    if (i == setting->Slave[j].MappingSpeaker[k]) {
                        SpeakerMapping[i].Object = setting->Slave[j].PrivateObj;
                        SpeakerMapping[i].ObjectType = setting->Slave[j].Type;
                        SpeakerMapping[i].Port = 0;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->MaxMicrophones; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_MONITOR) {
                for (k = 0; k < setting->Slave[j].MaxMicrophone; k++) {
                    if (i == setting->Slave[j].MappingMicrophone[k]) {
                        MicrophoneMapping[i].Object = setting->Slave[j].PrivateObj;
                        MicrophoneMapping[i].ObjectType = setting->Slave[j].Type;
                        MicrophoneMapping[i].Port = 0;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->MaxMachines; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_MOTOR) {
                for (k = 0; k < setting->Slave[j].MaxMachine; k++) {
                    if (i == setting->Slave[j].MappingMachine[k]) {
                        MachineMapping[i].Object = setting->Slave[j].PrivateObj;
                        MachineMapping[i].ObjectType = setting->Slave[j].Type;
                        MachineMapping[i].Port = 0;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->MaxServos; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_MOTOR) {
                for (k = 0; k < setting->Slave[j].MaxServo; k++) {
                    if (i == setting->Slave[j].MappingServo[k]) {
                        ServoMapping[i].Object = setting->Slave[j].PrivateObj;
                        ServoMapping[i].ObjectType = setting->Slave[j].Type;
                        if (setting->Slave[j].MaxServo == 1 || setting->Slave[j].MaxServo == 4)
                          ServoMapping[i].subType = CIA402_TYPE;
                        else
                          ServoMapping[i].subType = _3AXIS_TYPE;
                        ServoMapping[i].Port = k;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->MaxEncoders; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_MOTOR) {
                for (k = 0; k < setting->Slave[j].MaxEncoder; k++) {
                    if (i == setting->Slave[j].MappingEncoder[k]) {
                        EncoderMapping[i].Object = setting->Slave[j].PrivateObj;
                        EncoderMapping[i].ObjectType = setting->Slave[j].Type;
                        EncoderMapping[i].Port = k;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_MONITOR) {
            for (j = 0; j < setting->Slave[i].MaxVoltagePin; j++) {
                k = setting->Slave[i].MappingVoltagePin[j];
                if (k >= 0 && (uint32_t)k < setting->MaxDecimalDataPins) {
                    DecimalDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                    DecimalDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                    DecimalDataPinMapping[k].subType = FS_VOLTAGE;
                    DecimalDataPinMapping[k].Port = j; // here, Port mean Pin, Voltage is pin not port
                    DecimalDataPinMapping[k].Out = 0;
                }
            }
        }
    }
    for (i = 0; i < setting->MaxEMSensors; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_SENSOR) {
                for (k = 0; k < setting->Slave[j].MaxEMSensor; k++) {
                    if (i == setting->Slave[j].MappingEMSensor[k]) {
                        EMSensorMapping[i].Object = setting->Slave[j].PrivateObj;
                        EMSensorMapping[i].ObjectType = setting->Slave[j].Type;
                        EMSensorMapping[i].Port = 0;
                    }
                }
            }
        }
    }
    for (i = 0; i < setting->MaxForceSensors; i++) {
        for (j = 0; j < setting->SlaveCount; j++) {
            if (setting->Slave[j].Type == SLAVE_SENSOR) {
                for (k = 0; k < setting->Slave[j].MaxForceSensor; k++) {
                    if (i == setting->Slave[j].MappingForceSensor[k]) {
                        ForceSensorMapping[i].Object = setting->Slave[j].PrivateObj;
                        ForceSensorMapping[i].ObjectType = setting->Slave[j].Type;
                        ForceSensorMapping[i].Port = 0;
                    }
                }
            }
        }
    }

    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_DIQ || setting->Slave[i].Type == THIRD_SLAVE_DIQ) {
            for (j = 0; (uint32_t)j < setting->Slave[i].MaxDO; j++) {
                k = setting->Slave[i].MappingDO[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxDigitalPins) {
                        Dio[k].Object = setting->Slave[i].PrivateObj; 
                        Dio[k].ObjectType = setting->Slave[i].Type;
                        Dio[k].Pin = j; 
                        Dio[k].Out = 1; 
                }
            }

            for (j = 0; (uint32_t)j < setting->Slave[i].MaxDI; j++) {
                k = setting->Slave[i].MappingDI[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxDigitalPins) {
                        Dio[k].Object = setting->Slave[i].PrivateObj; 
                        Dio[k].ObjectType = setting->Slave[i].Type;
                        Dio[k].Pin = j; 
                        Dio[k].Out = 0; 
                }
            }
        }
    }

    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_AIQ) {
            for (j = 0; (uint32_t)j < setting->Slave[i].MaxAO; j++) {
                k = setting->Slave[i].MappingAO[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxIntegerDataPins) {
                        IntegerDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                        IntegerDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                        IntegerDataPinMapping[k].subType = FS_ANALOG;
                        IntegerDataPinMapping[k].Pin = j; 
                        IntegerDataPinMapping[k].Out = 1; 
                }
            }

            for (j = 0; (uint32_t)j < setting->Slave[i].MaxAI; j++) {
                k = setting->Slave[i].MappingAI[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxIntegerDataPins) {
                        IntegerDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                        IntegerDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                        IntegerDataPinMapping[k].subType = FS_ANALOG;
                        IntegerDataPinMapping[k].Pin = j; 
                        IntegerDataPinMapping[k].Out = 0; 
                }
            }
        }
    }
    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_ACP) {
            for (j = 0; j < setting->Slave[i].MaxVP; j++) {
                k = setting->Slave[i].MappingVP[j];
                if (k >= 0 && (uint32_t)k < setting->MaxDecimalDataPins) {
                    DecimalDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                    DecimalDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                    DecimalDataPinMapping[k].subType = FS_POWER;
                    DecimalDataPinMapping[k].Port = j; // here, Port mean Pin, Voltage is pin not port
                    DecimalDataPinMapping[k].Out = 1;
                }
            }
            for (j = 0; j < setting->Slave[i].MaxVS; j++) {
                k = setting->Slave[i].MappingVS[j];
                if (k >= 0 && (uint32_t)k < setting->MaxDecimalDataPins) {
                    DecimalDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                    DecimalDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                    DecimalDataPinMapping[k].subType = FS_POWER;
                    DecimalDataPinMapping[k].Port = j; // here, Port mean Pin, Voltage is pin not port
                    DecimalDataPinMapping[k].Out = 1;
                }
            }
        }
    }
    for (i = 0; i < setting->SlaveCount; i++) {
        if (setting->Slave[i].Type == SLAVE_CIQ) {
            for (j = 0; (uint32_t)j < setting->Slave[i].MaxDO; j++) {
                k = setting->Slave[i].MappingDO[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxDigitalPins) {
                        Dio[k].Object = setting->Slave[i].PrivateObj; 
                        Dio[k].ObjectType = setting->Slave[i].Type;
                        Dio[k].Pin = j; 
                        Dio[k].Out = 1; 
                }
            }

            for (j = 0; (uint32_t)j < setting->Slave[i].MaxDI; j++) {
                k = setting->Slave[i].MappingDI[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxDigitalPins) {
                        Dio[k].Object = setting->Slave[i].PrivateObj; 
                        Dio[k].ObjectType = setting->Slave[i].Type;
                        Dio[k].Pin = j; 
                        Dio[k].Out = 0; 
                }
            }
            for (j = 0; (uint32_t)j < setting->Slave[i].MaxAO; j++) {
                k = setting->Slave[i].MappingAO[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxIntegerDataPins) {
                        IntegerDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                        IntegerDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                        IntegerDataPinMapping[k].subType = FS_ANALOG;
                        IntegerDataPinMapping[k].Pin = j; 
                        IntegerDataPinMapping[k].Out = 1; 
                }
            }

            for (j = 0; (uint32_t)j < setting->Slave[i].MaxAI; j++) {
                k = setting->Slave[i].MappingAI[j]; 
                if (k >= 0 && (uint32_t)k < setting->MaxIntegerDataPins) {
                        IntegerDataPinMapping[k].Object = setting->Slave[i].PrivateObj;
                        IntegerDataPinMapping[k].ObjectType = setting->Slave[i].Type;
                        IntegerDataPinMapping[k].subType = FS_ANALOG;
                        IntegerDataPinMapping[k].Pin = j; 
                        IntegerDataPinMapping[k].Out = 0; 
                }
            }
            for (j = 0; j < setting->Slave[i].MaxSerial; j++) {
                k = setting->Slave[i].MappingSerial[j];
                if (k >= 0 && (uint32_t)k < setting->MaxSerials) {
                    SerialMapping[k].Object = setting->Slave[i].PrivateObj;
                    SerialMapping[k].ObjectType = setting->Slave[i].Type;
                    SerialMapping[k].Port = j;
                }
            }
        }
    }

    EcatMaster.readSettings(&myEcSetting);
    myEcSetting.IgnoreBiosOverride = setting->IgnoreOverride;
    if (setting->SyncSafeOP) {
        myEcSetting.EnableErrorBusReactionSyncUnitToSafeOp = setting->SyncSafeOP;
        myEcSetting.EnableErrorBusReactionSyncUnitToSafeOpAutoRestart = setting->AutoRestart;
    }
    if (setting->DcMode != 0)
        myEcSetting.DcSyncMode = (setting->DcMode == 1) ? ECAT_MASTER_SHIFT : ECAT_BUS_SHIFT;
    EcatMaster.saveSettings(&myEcSetting);

    EthernetPort ethPort = ECAT_ETH_0;
    if (!setting->IgnoreOverride) {
        ethPort = ECAT_ETH_0;
    } else {
        if (setting->Redundant) ethPort = ECAT_ETH_REDUNDANCY;
        else ethPort = ECAT_ETH_0;
    }

    if (setting->ENIName != NULL) {
        if (userInternalResourcePath != NULL)
            sprintf(eniPath, "%smyeccfg\\", userInternalResourcePath); 
        else
            sprintf(eniPath, "B:\\resource\\myeccfg\\"); 
        strcat(eniPath, "eni.xml"); 
        rc = EcatMaster.begin(ethPort, eniPath);
    } else {
        rc = EcatMaster.begin(ethPort, NULL);
    }
    if (rc < 0) {
        Serial.print("Begin - ");
        printErrorMessage(rc);
        free(Dio);
        free(SerialMapping);
        releaseEVA(setting);
        return rc;
    }

    EcatMaster.attachErrorCallback(ErrorCallback);
    
    if ((EventQueue = CreateBufQueue(1024, 16)) == NULL) {
        Serial.println("ERROR: CreateBufQueue(EventQueue) failed.");
        return -1;
    }

    _VA_CNC[0] = &VirtualCNC1;
    VirtualCNC1.init(MachineMapping[0].Object);
    _VA_CNC[1] = &VirtualCNC2;
    VirtualCNC2.init(MachineMapping[1].Object);
    _VA_CNC[2] = &VirtualCNC3;
    VirtualCNC3.init(MachineMapping[2].Object);
    _VA_CNC[3] = &VirtualCNC4;
    VirtualCNC4.init(MachineMapping[3].Object);
    _VA_CNC_SIZE = 4;
    _VA_ENC[0] = &VirtualEncoder1;
    VirtualEncoder1.init(EncoderMapping[0].Object, EncoderMapping[0].Port);
    _VA_ENC[1] = &VirtualEncoder2;
    VirtualEncoder2.init(EncoderMapping[1].Object, EncoderMapping[1].Port);
    _VA_ENC[2] = &VirtualEncoder3;
    VirtualEncoder3.init(EncoderMapping[2].Object, EncoderMapping[2].Port);
    _VA_ENC[3] = &VirtualEncoder4;
    VirtualEncoder4.init(EncoderMapping[3].Object, EncoderMapping[3].Port);
    _VA_ENC[4] = &VirtualEncoder5;
    VirtualEncoder5.init(EncoderMapping[4].Object, EncoderMapping[4].Port);
    _VA_ENC[5] = &VirtualEncoder6;
    VirtualEncoder6.init(EncoderMapping[5].Object, EncoderMapping[5].Port);
    _VA_ENC_SIZE = 6;
    if (mapping[0]) {
        if (Slave0.attach(ATTACH_ID(mapping[0]->AliasId, 0), EcatMaster, ATTACH_MODE(mapping[0]->AliasId)) != 0) {
            Serial.print("Seq ID:"); Serial.print(0); Serial.print(" Alias address:"); Serial.print(mapping[0]->AliasId); Serial.println("  attach error!");
        }

        if (Slave0.sdoUpload8(0x1C12, 0x00) == 0) {
            Slave0.sdoDownload8(0x1C12, 0x00, 0);
            Slave0.sdoDownload16(0x1C12, 0x01, 0x1600);
            Slave0.sdoDownload8(0x1C12, 0x00, 1);
        }

        if (Slave0.sdoUpload8(0x1C13, 0x00) == 0) {
            Slave0.sdoDownload8(0x1C13, 0x00, 0);
            Slave0.sdoDownload16(0x1C13, 0x01, 0x1A00);
            Slave0.sdoDownload8(0x1C13, 0x00, 1);
        }
    }
    Slave0.setDc(setting->CycleTime);  // Set Distributed Clock (DC) parameters for the motor
    CiA402Data* cia402;
    if (ServoMapping[0].Object != NULL) {
        int n = findObjectOrderN(ServoMapping[0].Object, ObjectPointer);
        cia402 = (CiA402Data*)setting->Slave[n].PrivateData;
        EthercatDevice_CiA402* cia402Obj;
        if (cia402 != NULL) {
            if (ServoMapping[0].subType == _3AXIS_TYPE)
                cia402Obj = ((EthercatDevice_DmpStepper_Generic*)(ServoMapping[0].Object))->cia402GetServo(ServoMapping[0].Port + 1, NULL);
            else
                cia402Obj = (EthercatDevice_CiA402*)ServoMapping[0].Object;

            if (cia402Obj != NULL) {
                cia402Obj->setCiA402Mode(CIA402_HOMING_MODE); delay(100);
                cia402Obj->hm_SetHomingMethod(cia402->cia402_homingMode[ServoMapping[0].Port]);
                cia402Obj->hm_SetHomingSpeeds(cia402->cia402_homing_v[ServoMapping[0].Port], 20);
                cia402Obj->hm_SetHomingAcceleration(cia402->cia402_homing_acc[ServoMapping[0].Port]);
                cia402Obj->setCiA402Mode(CIA402_PP_MODE); delay(100);
                cia402Obj->driveSetMaxMotorSpeed(cia402->cia402_max_v[ServoMapping[0].Port]);
            }
        }
        _VA_SERVO[0] = &VirtualServo1;
        VirtualServo1.init(VIRTUALSERVO_ETHERCAT);
        VirtualServo1.attach((void*)cia402Obj);
        if (ServoMapping[0].subType == CIA402_TYPE)
            VirtualServo1.angleMap(0.0, 360.0, 0.0, cia402->cia402_PPR[ServoMapping[0].Port]);
    }
    if (ServoMapping[1].Object != NULL) {
        int n = findObjectOrderN(ServoMapping[1].Object, ObjectPointer);
        cia402 = (CiA402Data*)setting->Slave[n].PrivateData;
        EthercatDevice_CiA402* cia402Obj;
        if (cia402 != NULL) {
            if (ServoMapping[1].subType == _3AXIS_TYPE)
                cia402Obj = ((EthercatDevice_DmpStepper_Generic*)(ServoMapping[1].Object))->cia402GetServo(ServoMapping[1].Port + 1, NULL);
            else
                cia402Obj = (EthercatDevice_CiA402*)ServoMapping[1].Object;

            if (cia402Obj != NULL) {
                cia402Obj->setCiA402Mode(CIA402_HOMING_MODE); delay(100);
                cia402Obj->hm_SetHomingMethod(cia402->cia402_homingMode[ServoMapping[1].Port]);
                cia402Obj->hm_SetHomingSpeeds(cia402->cia402_homing_v[ServoMapping[1].Port], 20);
                cia402Obj->hm_SetHomingAcceleration(cia402->cia402_homing_acc[ServoMapping[1].Port]);
                cia402Obj->setCiA402Mode(CIA402_PP_MODE); delay(100);
                cia402Obj->driveSetMaxMotorSpeed(cia402->cia402_max_v[ServoMapping[1].Port]);
            }
        }
        _VA_SERVO[1] = &VirtualServo2;
        VirtualServo2.init(VIRTUALSERVO_ETHERCAT);
        VirtualServo2.attach((void*)cia402Obj);
        if (ServoMapping[1].subType == CIA402_TYPE)
            VirtualServo2.angleMap(0.0, 360.0, 0.0, cia402->cia402_PPR[ServoMapping[1].Port]);
    }
    if (ServoMapping[2].Object != NULL) {
        int n = findObjectOrderN(ServoMapping[2].Object, ObjectPointer);
        cia402 = (CiA402Data*)setting->Slave[n].PrivateData;
        EthercatDevice_CiA402* cia402Obj;
        if (cia402 != NULL) {
            if (ServoMapping[2].subType == _3AXIS_TYPE)
                cia402Obj = ((EthercatDevice_DmpStepper_Generic*)(ServoMapping[2].Object))->cia402GetServo(ServoMapping[2].Port + 1, NULL);
            else
                cia402Obj = (EthercatDevice_CiA402*)ServoMapping[2].Object;

            if (cia402Obj != NULL) {
                cia402Obj->setCiA402Mode(CIA402_HOMING_MODE); delay(100);
                cia402Obj->hm_SetHomingMethod(cia402->cia402_homingMode[ServoMapping[2].Port]);
                cia402Obj->hm_SetHomingSpeeds(cia402->cia402_homing_v[ServoMapping[2].Port], 20);
                cia402Obj->hm_SetHomingAcceleration(cia402->cia402_homing_acc[ServoMapping[2].Port]);
                cia402Obj->setCiA402Mode(CIA402_PP_MODE); delay(100);
                cia402Obj->driveSetMaxMotorSpeed(cia402->cia402_max_v[ServoMapping[2].Port]);
            }
        }
        _VA_SERVO[2] = &VirtualServo3;
        VirtualServo3.init(VIRTUALSERVO_ETHERCAT);
        VirtualServo3.attach((void*)cia402Obj);
        if (ServoMapping[2].subType == CIA402_TYPE)
            VirtualServo3.angleMap(0.0, 360.0, 0.0, cia402->cia402_PPR[ServoMapping[2].Port]);
    }
    if (ServoMapping[3].Object != NULL) {
        int n = findObjectOrderN(ServoMapping[3].Object, ObjectPointer);
        cia402 = (CiA402Data*)setting->Slave[n].PrivateData;
        EthercatDevice_CiA402* cia402Obj;
        if (cia402 != NULL) {
            if (ServoMapping[3].subType == _3AXIS_TYPE)
                cia402Obj = ((EthercatDevice_DmpStepper_Generic*)(ServoMapping[3].Object))->cia402GetServo(ServoMapping[3].Port + 1, NULL);
            else
                cia402Obj = (EthercatDevice_CiA402*)ServoMapping[3].Object;

            if (cia402Obj != NULL) {
                cia402Obj->setCiA402Mode(CIA402_HOMING_MODE); delay(100);
                cia402Obj->hm_SetHomingMethod(cia402->cia402_homingMode[ServoMapping[3].Port]);
                cia402Obj->hm_SetHomingSpeeds(cia402->cia402_homing_v[ServoMapping[3].Port], 20);
                cia402Obj->hm_SetHomingAcceleration(cia402->cia402_homing_acc[ServoMapping[3].Port]);
                cia402Obj->setCiA402Mode(CIA402_PP_MODE); delay(100);
                cia402Obj->driveSetMaxMotorSpeed(cia402->cia402_max_v[ServoMapping[3].Port]);
            }
        }
        _VA_SERVO[3] = &VirtualServo4;
        VirtualServo4.init(VIRTUALSERVO_ETHERCAT);
        VirtualServo4.attach((void*)cia402Obj);
        if (ServoMapping[3].subType == CIA402_TYPE)
            VirtualServo4.angleMap(0.0, 360.0, 0.0, cia402->cia402_PPR[ServoMapping[3].Port]);
    }
    if (ServoMapping[4].Object != NULL) {
        int n = findObjectOrderN(ServoMapping[4].Object, ObjectPointer);
        cia402 = (CiA402Data*)setting->Slave[n].PrivateData;
        EthercatDevice_CiA402* cia402Obj;
        if (cia402 != NULL) {
            if (ServoMapping[4].subType == _3AXIS_TYPE)
                cia402Obj = ((EthercatDevice_DmpStepper_Generic*)(ServoMapping[4].Object))->cia402GetServo(ServoMapping[4].Port + 1, NULL);
            else
                cia402Obj = (EthercatDevice_CiA402*)ServoMapping[4].Object;

            if (cia402Obj != NULL) {
                cia402Obj->setCiA402Mode(CIA402_HOMING_MODE); delay(100);
                cia402Obj->hm_SetHomingMethod(cia402->cia402_homingMode[ServoMapping[4].Port]);
                cia402Obj->hm_SetHomingSpeeds(cia402->cia402_homing_v[ServoMapping[4].Port], 20);
                cia402Obj->hm_SetHomingAcceleration(cia402->cia402_homing_acc[ServoMapping[4].Port]);
                cia402Obj->setCiA402Mode(CIA402_PP_MODE); delay(100);
                cia402Obj->driveSetMaxMotorSpeed(cia402->cia402_max_v[ServoMapping[4].Port]);
            }
        }
        _VA_SERVO[4] = &VirtualServo5;
        VirtualServo5.init(VIRTUALSERVO_ETHERCAT);
        VirtualServo5.attach((void*)cia402Obj);
        if (ServoMapping[4].subType == CIA402_TYPE)
            VirtualServo5.angleMap(0.0, 360.0, 0.0, cia402->cia402_PPR[ServoMapping[4].Port]);
    }
    if (ServoMapping[5].Object != NULL) {
        int n = findObjectOrderN(ServoMapping[5].Object, ObjectPointer);
        cia402 = (CiA402Data*)setting->Slave[n].PrivateData;
        EthercatDevice_CiA402* cia402Obj;
        if (cia402 != NULL) {
            if (ServoMapping[5].subType == _3AXIS_TYPE)
                cia402Obj = ((EthercatDevice_DmpStepper_Generic*)(ServoMapping[5].Object))->cia402GetServo(ServoMapping[5].Port + 1, NULL);
            else
                cia402Obj = (EthercatDevice_CiA402*)ServoMapping[5].Object;

            if (cia402Obj != NULL) {
                cia402Obj->setCiA402Mode(CIA402_HOMING_MODE); delay(100);
                cia402Obj->hm_SetHomingMethod(cia402->cia402_homingMode[ServoMapping[5].Port]);
                cia402Obj->hm_SetHomingSpeeds(cia402->cia402_homing_v[ServoMapping[5].Port], 20);
                cia402Obj->hm_SetHomingAcceleration(cia402->cia402_homing_acc[ServoMapping[5].Port]);
                cia402Obj->setCiA402Mode(CIA402_PP_MODE); delay(100);
                cia402Obj->driveSetMaxMotorSpeed(cia402->cia402_max_v[ServoMapping[5].Port]);
            }
        }
        _VA_SERVO[5] = &VirtualServo6;
        VirtualServo6.init(VIRTUALSERVO_ETHERCAT);
        VirtualServo6.attach((void*)cia402Obj);
        if (ServoMapping[5].subType == CIA402_TYPE)
            VirtualServo6.angleMap(0.0, 360.0, 0.0, cia402->cia402_PPR[ServoMapping[5].Port]);
    }
    _VA_SERVO_SIZE = 6;

    if (userCallback) _userCallback = userCallback;
    EcatMaster.attachCyclicCallback(_CyclicCallback);

    if (!skipStart) {
        rc = EcatMaster.start(setting->CycleTime, ECAT_SYNC); 
        if (rc < 0) {
            Serial.print("Start - ");
            printErrorMessage(rc);
        }
    }
    
    for (j = 0; j < setting->SlaveCount; j++) {
        if (setting->Slave[j].Type == SLAVE_MONITOR) { // Enable Counter
            ((EthercatDevice_DmpMIC_Generic*)setting->Slave[j].PrivateObj)->counterSetMode(3, 1);
        }
    }

    Setting = setting;
    DIO = Dio;
    BUZZER = BuzzerMapping;
    INTEGER = IntegerDataPinMapping;
    DECIMAL = DecimalDataPinMapping;

    myHelper.start(0);
    _taskRTC = myHelper.startLoop(100 * 1024);
    if (_taskRTC == NULL) {
        printf("Error: myHelper init fail");
        return 1;
    }
    _taskRTC->registerFunc(_task_handler);
    _taskRTC->start();

    return 0;
}

void MyEVA::end()
{
    EcatMaster.stop();
    EcatMaster.end();
    free(DIO);
    free(BUZZER);
    free(INTEGER);
    free(DECIMAL);
    releaseEVA(Setting);
    Setting = NULL;
    DIO = NULL;
}

int MyEVA::digitalDataRead(int pin) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxDigitalPins || DIO[pin].Out == 1 || DIO[pin].Object == NULL)
        return ret;

    if (DIO[pin].ObjectType == SLAVE_CIQ)
        ret = ((EthercatDevice_DmpCIQ_Generic*)DIO[pin].Object)->digitalRead(DIO[pin].Pin);
    else if (DIO[pin].ObjectType == THIRD_SLAVE_DIQ)
        ret = ((EthercatDevice_Generic*)DIO[pin].Object)->pdoBitRead(DIO[pin].Pin);
    else
        ret = ((EthercatDevice_DmpDIQ_Generic*)DIO[pin].Object)->digitalRead(DIO[pin].Pin);

    return ret;
}

int MyEVA::digitalDataWrite(int pin, uint8_t data) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxDigitalPins || DIO[pin].Out == 0 || DIO[pin].Object == NULL)
        return ret;

    if (DIO[pin].ObjectType == SLAVE_CIQ)
        ret = ((EthercatDevice_DmpCIQ_Generic*)DIO[pin].Object)->digitalWrite(DIO[pin].Pin, data);
    else if (DIO[pin].ObjectType == THIRD_SLAVE_DIQ)
        ret = ((EthercatDevice_Generic*)DIO[pin].Object)->pdoBitWrite(DIO[pin].Pin, data);
    else
        ret = ((EthercatDevice_DmpDIQ_Generic*)DIO[pin].Object)->digitalWrite(DIO[pin].Pin, data);

    return ret;
}

int MyEVA::integerDataRead(int pin) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins || INTEGER[pin].Object == NULL || INTEGER[pin].Out == 1)
        return ret;

    switch (INTEGER[pin].subType) {
    case FS_ANALOG:
        if (INTEGER[pin].ObjectType == SLAVE_CIQ)
            ret = ((EthercatDevice_DmpCIQ_Generic*)INTEGER[pin].Object)->analogRead(INTEGER[pin].Pin);
        else
            ret = ((EthercatDevice_DmpAIQ_Generic*)INTEGER[pin].Object)->analogRead(INTEGER[pin].Pin);
        break;
    case FS_COUNTER:
        ret = ((EthercatDevice_DmpMIC_Generic*)INTEGER[pin].Object)->counterRead(INTEGER[pin].Port);
        break;
    }

    return ret;
}

int MyEVA::integerDataWrite(int pin, int32_t data) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins || INTEGER[pin].Object == NULL || INTEGER[pin].Out == 0)
        return ret;

    switch (INTEGER[pin].subType) {
    case FS_ANALOG:
        if (INTEGER[pin].ObjectType == SLAVE_CIQ)
            ret = ((EthercatDevice_DmpCIQ_Generic*)INTEGER[pin].Object)->analogWrite(INTEGER[pin].Pin, data);
        else
            ret = ((EthercatDevice_DmpAIQ_Generic*)INTEGER[pin].Object)->analogWrite(INTEGER[pin].Pin, data);
        break;
    }

    return ret;
}

double MyEVA::decimalDataRead(int pin) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxDecimalDataPins || DECIMAL[pin].Object == NULL || DECIMAL[pin].Out == 1)
        return ret;

    switch (DECIMAL[pin].subType) {
    case FS_VOLTAGE:
        ret = ((EthercatDevice_DmpVM_Generic*)DECIMAL[pin].Object)->voltageRead(DECIMAL[pin].Port);
        break;
    case FS_POWER:
        ret = ((EthercatDevice_DmpACPWR_Generic*)DECIMAL[pin].Object)->getVoltageSetting();
        break;
    }

    return ret;
}

int MyEVA::decimalDataWrite(int pin, double data) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxDecimalDataPins || DECIMAL[pin].Object == NULL || DECIMAL[pin].Out == 0)
        return ret;

    switch (DECIMAL[pin].subType) {
    case FS_POWER:
        //ret = ((EthercatDevice_DmpACPWR_Generic*)DECIMAL[pin].Object)->configVoltageSetting(DECIMAL[pin].Port, data);
        ret = ((EthercatDevice_DmpACPWR_Generic*)DECIMAL[pin].Object)->configVoltageSetting(data);
        break;
    }

    return ret;
}

int MyEVA::integerDataPinMode(int pin, uint32_t range) {
    int ret = -1;
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins || INTEGER[pin].Object == NULL)
        return ret;

    switch (INTEGER[pin].subType) {
    case FS_ANALOG:
        if (INTEGER[pin].Out == 1) {
            if (INTEGER[pin].ObjectType == SLAVE_CIQ)
                ret = ((EthercatDevice_DmpCIQ_Generic*)INTEGER[pin].Object)->aoPinMode(INTEGER[pin].Pin, range);
            else 
                ret = ((EthercatDevice_DmpAIQ_Generic*)INTEGER[pin].Object)->aoPinMode(INTEGER[pin].Pin, range);
        } else {
            if (INTEGER[pin].ObjectType == SLAVE_CIQ)
                ret = ((EthercatDevice_DmpCIQ_Generic*)INTEGER[pin].Object)->aiPinMode(INTEGER[pin].Pin, range);
            else 
                ret = ((EthercatDevice_DmpAIQ_Generic*)INTEGER[pin].Object)->aiPinMode(INTEGER[pin].Pin, range);
        }
    break;
    }

    return ret;
}
int MyEVA::digitalWrite(int pin, uint8_t val)
{
    if (Setting == NULL || pin >= Setting->MaxDigitalPins ||
        DIO[pin].Out == 0 ||
        DIO[pin].Object == NULL)
        return -1;

    return digitalDataWrite(pin, val);
}

int MyEVA::digitalRead(int pin)
{
    if (Setting == NULL || pin >= Setting->MaxDigitalPins ||
        DIO[pin].Out == 1 ||
        DIO[pin].Object == NULL)
        return LOW;

    return digitalDataRead(pin);
}

int MyEVA::analogPinMode(int pin, uint32_t range)
{
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins ||
        INTEGER[pin].Object == NULL || INTEGER[pin].subType != FS_ANALOG)
        return -1;

    return integerDataPinMode(pin, range);
}

int MyEVA::analogWrite(int pin, int32_t val)
{
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins ||
        INTEGER[pin].Out == 0 ||
        INTEGER[pin].Object == NULL || INTEGER[pin].subType != FS_ANALOG)
        return -1;

    return integerDataWrite(pin, val);
}
int MyEVA::voltageWrite(int pin, double val)
{
    int ret;
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins ||
        INTEGER[pin].Out == 0 ||
        INTEGER[pin].Object == NULL || INTEGER[pin].subType != FS_ANALOG)
        return -1;

    if (INTEGER[pin].ObjectType == SLAVE_CIQ)
        ret = ((EthercatDevice_DmpCIQ_Generic*)INTEGER[pin].Object)->voltageWrite(INTEGER[pin].Pin, val);
    else
        ret = ((EthercatDevice_DmpAIQ_Generic*)INTEGER[pin].Object)->voltageWrite(INTEGER[pin].Pin, val);
    return ret;
}

int MyEVA::analogRead(int pin)
{
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins ||
        INTEGER[pin].Out == 1 ||
        INTEGER[pin].Object == NULL || INTEGER[pin].subType != FS_ANALOG)
        return -1;

    return integerDataRead(pin);
}
double MyEVA::voltageRead(int pin)
{
    double ret = -2.0;
    if (Setting == NULL || pin >= Setting->MaxIntegerDataPins ||
        INTEGER[pin].Out == 1 ||
        INTEGER[pin].Object == NULL || INTEGER[pin].subType != FS_ANALOG)
        return -1.0;

    if (INTEGER[pin].ObjectType == SLAVE_CIQ)
        ret = ((EthercatDevice_DmpCIQ_Generic*)INTEGER[pin].Object)->voltageRead(INTEGER[pin].Pin);
    else
        ret = ((EthercatDevice_DmpAIQ_Generic*)INTEGER[pin].Object)->voltageRead(INTEGER[pin].Pin);
    return ret;
}

int MyEVA::tone(int pin, uint32_t freq, uint32_t duration)
{
    if (Setting == NULL || pin >= Setting->MaxBuzzerPins ||
        BUZZER[pin].Object == NULL)
        return -1;

    return ((EthercatDevice_DmpHID_Generic*)BUZZER[pin].Object)->buzzer(freq, duration);
}

int getMySeqIDfromAlias(int aliasId) {
    int index = -1;

    for (int i=0; i<NUM_SLAVE; i++) {
        if (Setting->Slave[i].AliasId == aliasId) {
            index = i;
            break;
        }
    }

    return index;
}

double MyEVA::getUsVoltage(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) { recoredUs[0] = systemPowerVoltage(); return recoredUs[0]; }

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU) { recoredUs[index+1] = 0.0; return 0.0; }

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetSystemPowerVoltage()) { helperYield(); }

    recoredUs[index+1] = ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getSystemPowerVoltage();

    return recoredUs[index+1];
}

double MyEVA::getUpVoltage(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) { recoredUp[0] = peripheralPowerVoltage(); return recoredUp[0]; }

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU)  { recoredUp[index+1] = 0.0; return 0.0; }

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetPeripheralPowerVoltage()) { helperYield(); }

    recoredUp[index+1] = ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getPeripheralPowerVoltage();

    return recoredUp[index+1];
}

double MyEVA::getIsCurrent(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) {
        refreshIsIp(Setting);
        recoredIs[0] = _master_Is;
        return _master_Is;
    }

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU) { recoredIs[index+1] = 0.0; return 0.0; }

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetSystemPowerCurrent()) { helperYield(); }

    myIS[index] = ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getSystemPowerCurrent();

    refreshIsIp(Setting);

    recoredIs[index+1] = Setting->Slave[index].Is; 

    return recoredIs[index+1];
}

double MyEVA::getIpCurrent(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) {
        refreshIsIp(Setting);
        recoredIp[0] = _master_Ip;
        return _master_Ip;
    }

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU) { recoredIp[index+1] = 0.0; return 0.0; }

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetPeripheralPowerCurrent()) { helperYield(); }

    myIP[index] = ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getPeripheralPowerCurrent();

    refreshIsIp(Setting);

    recoredIp[index+1] = Setting->Slave[index].Ip; 

    return recoredIp[index+1];
}

double MyEVA::getTemperature(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) { recoredTemp[0] = cpuTemperature(); return recoredTemp[0]; }

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU) { recoredTemp[index+1] = 0.0; return 0.0; }

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetSystemTemperature()) { helperYield(); }

    recoredTemp[index+1] = ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getSystemTemperature();

    return recoredTemp[index+1];
}

int MyEVA::getWorkingHours(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) return 0;

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU) return 0.0;

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetWorkingHours()) { helperYield(); };

    return ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getWorkingHours();
}

int MyEVA::getBootTimes(short aliasId)
{
    int index = -1;
    unsigned long tt = 0;

    if (aliasId == -1) return 0;

    if (Setting == NULL)
        return -1;

    index = getMySeqIDfromAlias(aliasId);

    if (index < 0 || !Setting->Slave[index].haveMCU) return 0.0;

    while (!((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->tryToGetBootTimes()) { helperYield(); };

    return ((_EthercatDevice_DmpCommonDriver*)Setting->Slave[index].PrivateObj)->getBootTimes();
}
void _task_handler()
{
    uint8_t buffer[16];


    if (enableCheckCBError) {
        if (!QueueEmpty(EventQueue) && PopBufQueue(EventQueue, buffer) == true) {
            uint32_t code = ((uint32_t *)buffer)[0] & ~(1 << 31);
            if (((uint32_t *)buffer)[0] & (1 << 31)) {
                printErrorMessage(code);
            } else {
                printEventMessage(code);
            }
        }
    }
}


#define COUNTMAX    (30)
#define BUFFERSIZE  (256)

#include "stdarg.h"
MyVirtualCNC::MyVirtualCNC()
{
    _slave = _buffer = NULL;
    _machineOn = false;
    updateCount = 0;
}

void MyVirtualCNC::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
    _buffer = (char*)malloc(BUFFERSIZE);
    
    // Temp
    ((EthercatDevice_DmpStepper_Generic*)_slave)->machineServoOn();
    vid = ((_EthercatDevice_DmpCommonDriver*)_slave)->getVendorID();
    pid = ((_EthercatDevice_DmpCommonDriver*)_slave)->getProductCode();
}

int MyVirtualCNC::begin(void)
{
    if (_slave == NULL) return -1;
}

int MyVirtualCNC::machineOn(void)
{
    int ret = 0;
    bool _tout = true;
    unsigned long t = 0;
    
    if (_slave == NULL) return -1;

    ret = ((EthercatDevice_DmpStepper_Generic*)_slave)->machineServoOn();
    
    t = millis();
    while ((millis() - t) < 1000) {
        if (((EthercatDevice_DmpStepper_Generic*)_slave)->machineIsServoOn() == 1) { _tout = false; break; }
        updateCount++;
        if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); } // 設 0，立即生效
    }
    
    if (_tout) return -1;
    
    return ret;
}

int MyVirtualCNC::disableSoftLimit(void)
{
    int ret = 0;
    bool _tout = true;
    unsigned long t = 0;
    
    if (_slave == NULL) return -1;

    t = millis();
    while ((millis() - t) < 1000) {
        ((EthercatDevice_DmpStepper_Generic*)_slave)->machineServoOn();
        if (((EthercatDevice_DmpStepper_Generic*)_slave)->machineIsServoOn() == 1) { _tout = false; break; }
        updateCount++;
        if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); } // 設 0，立即生效
    }
    
    if (_tout) return -1;
    
    ret = ((EthercatDevice_DmpStepper_Generic*)_slave)->machineDisableSoftLimit(); // It is sdo, block function
    
    return ret;
}

unsigned char MyVirtualCNC::getLimitInputs()
{
    //if (vid == 0x00000BC3 && pid == 0x0086D0D6)
    return ((EthercatDevice_DmpStepper_Generic*)_slave)->sdoUpload8(0x50E3, 0);
    
    //return 0;
}

unsigned char MyVirtualCNC::getHomeInputs()
{
    //if (vid == 0x00000BC3 && pid == 0x0086D0E8)
    return ((EthercatDevice_DmpStepper_Generic*)_slave)->sdoUpload8(0x50E3, 0);
    
    //return 0;
}

unsigned char MyVirtualCNC::getAlarmInputs()
{
    // if (vid == 0x00000BC3 && pid == 0x0086D0E8)
    return ((EthercatDevice_DmpStepper_Generic*)_slave)->sdoUpload8(0x50E4, 0);
    
    //return 0;
}

void MyVirtualCNC::setDACVoltage(double outV)
{
    //if (vid == 0x00000BC3 && pid == 0x0086D0E8)
    ((EthercatDevice_DmpStepper_Generic*)_slave)->sdoDownload(0x5040, 0, &outV, sizeof(outV));
}

uint8_t MyVirtualCNC::motorIsMoving()
{
    uint8_t state;
    ((EthercatDevice_DmpStepper_Generic*)_slave)->sdoUpload(0x50E1, 0, &state, sizeof(state));
    
    return (state & 0x04) >> 2;
}

int MyVirtualCNC::gcode(char *format, ...)
{
    if (_buffer == NULL) {
        printf("No _buffer\n");
        return -1;
    }
    
    if (_slave == NULL) return -1;
    
    if (_machineOn == false) {
        _machineOn = true;
        ((EthercatDevice_DmpStepper_Generic*)_slave)->machineServoOn();
        ((EthercatDevice_DmpStepper_Generic*)_slave)->update();
    }

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    va_list aptr;
    int ret;

    va_start(aptr, format);
    ret = vsprintf(_buffer, format, aptr);
    va_end(aptr);
    
    // if (((_EthercatDevice_DmpCommonDriver*)_slave)->getVendorID() == 0x00000BC3 && ((_EthercatDevice_DmpCommonDriver*)_slave)->getProductCode() == 0x0086D0E8)
        // return ((_EthercatDevice_DmpCommonDriver*)_slave)->sdoDownload(0x50FF, 0, _buffer, 64);
   
    return ((EthercatDevice_DmpStepper_Generic*)_slave)->machineGcode(_buffer);
}

int MyVirtualCNC::gcode(const String &s) {
    return gcode("%s", s.c_str());
}


MyVirtualEMSensor::MyVirtualEMSensor() {
    _slave = NULL;
    updateCount = 0;
    _bufSize = 256;
}

void MyVirtualEMSensor::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
    memset(rawData, 0, sizeof(rawData));
}

int MyVirtualEMSensor::begin(void)
{
    if (_slave == NULL) return -1;
}

double MyVirtualEMSensor::readTemperature(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadTemperature();
}

double MyVirtualEMSensor::readHumidity(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadHumidity();
}

int MyVirtualEMSensor::readPressure(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadPressure();
}

int MyVirtualEMSensor::readPM25(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadPM25();
}

int MyVirtualEMSensor::readCO2(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadCO2();
}

int MyVirtualEMSensor::readFlammableGas(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadFlammableGas();
}

int MyVirtualEMSensor::readCO(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadCO();
}

int MyVirtualEMSensor::readO2(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadO2();
}

int MyVirtualEMSensor::readIllumination(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadIllumination();
}

int MyVirtualEMSensor::readPIR(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->environmentReadPIR();
}

int MyVirtualEMSensor::readBatteryStatus(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->batteryReadStatus();
}

int MyVirtualEMSensor::light(int value)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->emergencyLightWrite(value);
}

int MyVirtualEMSensor::digitalWrite(uint8_t pin, uint8_t value)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->digitalWrite(pin, value);
}

int MyVirtualEMSensor::digitalRead(uint8_t pin)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->digitalRead(pin);
}

int MyVirtualEMSensor::setVolume(uint16_t volume)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpEM_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->speakerSetVolume(volume);
}

int MyVirtualEMSensor::play(EthercatAudioRawType rawData)
{
    if (_slave == NULL) return -1;
    
    ((EthercatDevice_DmpEM_Generic*)_slave)->update();
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->speakerWrite(rawData);
}

int MyVirtualEMSensor::play(char* buf, int size)
{
    int i, bufSize;
    if (_slave == NULL) return -1;

    if (size == _bufSize) {
        memcpy((void*)rawData, (void*)buf, _bufSize);
    } else {
        bufSize = (size > _bufSize) ? _bufSize : size;
          
        for (i=0; i<bufSize; i++)
            *(((unsigned char*)rawData) + i) = buf[i];
        
        if (bufSize < _bufSize) {
            for (; i<_bufSize; i++)
                *(((unsigned char*)rawData) + i) = 0;
        }
    }
    
    ((EthercatDevice_DmpEM_Generic*)_slave)->update();
    ((EthercatDevice_DmpEM_Generic*)_slave)->update();
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->speakerWrite(rawData);
}

int MyVirtualEMSensor::update()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpEM_Generic*)_slave)->update();
}


MyVirtualEncoder::MyVirtualEncoder()
{
    _slave = NULL;
    updateCount = 0;
}

void MyVirtualEncoder::init(void * slave, int portNumber)
{
    if (slave == NULL) return;
    
    _slave = slave;
    
    if (portNumber == 0)
        _pn = ECAT_ENCODER_1;
    else if (portNumber == 1)
        _pn = ECAT_ENCODER_2;
    else if (portNumber == 2)
        _pn = ECAT_ENCODER_3;
    else
        _pn = ECAT_ENCODER_1;
}

int MyVirtualEncoder::begin(void)
{
    if (_slave == NULL) return -1;
}

void MyVirtualEncoder::write(unsigned long value)
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpStepper_Generic*)_slave)->encoderWrite(_pn, value);
}

unsigned long MyVirtualEncoder::read(void)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpStepper_Generic*)_slave)->encoderRead(_pn);
}

int MyVirtualEncoder::directionRead(void)
{
    int ret;
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ret = ((EthercatDevice_DmpStepper_Generic*)_slave)->encoderDirectionRead(_pn);
    
    return (ret == 0) ? 1 : -1;
}

// For internal use
void MyVirtualEncoder::setMode(uint8_t mode) {
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpStepper_Generic*)_slave)->configEncoderMode(_pn, mode);
}

void MyVirtualEncoder::setIndexReset(bool _on_off)
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpStepper_Generic*)_slave)->configEncoderIndexReset(_pn, _on_off);
}

void MyVirtualEncoder::setDigitalFilter(unsigned long width) {
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpStepper_Generic*)_slave)->configEncoderDigitalFilter(_pn, width);
}

void MyVirtualEncoder::setInputPolarity(bool pinA, bool pinB, bool pinZ) {
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpStepper_Generic*)_slave)->configEncoderInputPolarity(_pn, pinA, pinB, pinZ);
}

void MyVirtualEncoder::setRange(unsigned long val, bool condition) {
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpStepper_Generic*)_slave)->configEncoderRange(_pn, val);
}

uint32_t MyVirtualEncoder::getRange() {
    if (_slave == NULL) return 0L;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpStepper_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpStepper_Generic*)_slave)->getEncoderRange(_pn);
}


MyVirtualForceSensor::MyVirtualForceSensor() {
    _slave = NULL;
}

void MyVirtualForceSensor::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
}

int MyVirtualForceSensor::begin(void)
{
    if (_slave == NULL) return -1;
}

uint32_t MyVirtualForceSensor::getRaw(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getRaw(ch);
}

float MyVirtualForceSensor::getStress(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getStress(ch);
}

float MyVirtualForceSensor::getFz(void)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getFz();
}

float MyVirtualForceSensor::getMx(void)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getMx();
}

float MyVirtualForceSensor::getMy(void)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getMy();
}

int MyVirtualForceSensor::userSoftReset(void)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->userSoftReset();
}

int MyVirtualForceSensor::resetMCP4461(void)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->resetMCP4461();
}

int MyVirtualForceSensor::setFootLength(uint32_t length)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setFootLength(length);
}

int MyVirtualForceSensor::setFootWidth(uint32_t width)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setFootWidth(width);
}

int MyVirtualForceSensor::setSensorFilter(int ch, float filter)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setSensorFilter(ch, filter);
}

int MyVirtualForceSensor::setSensorScale(int ch, float scale)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setSensorScale(ch, scale);
}

int MyVirtualForceSensor::setMCP4461Reg(uint16_t address, uint16_t value)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setMCP4461Reg(address, value);
}

int MyVirtualForceSensor::setAD7124Filter(int ch, uint32_t filter)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAD7124Filter(ch, filter);
}

int MyVirtualForceSensor::setAD7124PGA(int ch, uint8_t pga)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAD7124PGA(ch, pga);
}

int MyVirtualForceSensor::setAD7124Offset(int ch, uint32_t offset)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAD7124Offset(ch, offset);
}

int MyVirtualForceSensor::setAD7124Gain(int ch, uint32_t gain)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAD7124Gain(ch, gain);
}

int MyVirtualForceSensor::setAutoPGAEnable(int ch, bool enable)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAutoPGAEnable(ch, enable);
}

int MyVirtualForceSensor::setAutoAdjustMCP4461()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAutoAdjustMCP4461();
}

int MyVirtualForceSensor::setAutoAD7124MidValue()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->setAutoAD7124MidValue();
}

uint32_t MyVirtualForceSensor::getFootLength()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getFootLength();
}

uint32_t MyVirtualForceSensor::getFootWidth()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getFootWidth();
}

uint16_t MyVirtualForceSensor::getMCP4461Reg(uint16_t address)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getMCP4461Reg(address);
}

uint16_t MyVirtualForceSensor::getCalculationMCP4461(uint16_t ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getCalculationMCP4461(ch);
}

uint32_t MyVirtualForceSensor::getAD7124Filter(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getAD7124Filter(ch);
}

uint32_t MyVirtualForceSensor::getAD7124Offset(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getAD7124Offset(ch);
}

uint32_t MyVirtualForceSensor::getAD7124Gain(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getAD7124Gain(ch);
}

uint8_t MyVirtualForceSensor::getAD7124PGA(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getAD7124PGA(ch);
}

float MyVirtualForceSensor::getSensorFilter(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getSensorFilter(ch);
}

float MyVirtualForceSensor::getSensorScale(int ch)
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpForce_Generic*)_slave)->getSensorScale(ch);
}


MyVirtualSpeaker::MyVirtualSpeaker() {
    _slave = NULL;
    updateCount = 0;
    _bufSize = 256;
}

void MyVirtualSpeaker::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
    memset(rawData, 0, sizeof(rawData));
}

int MyVirtualSpeaker::begin(void)
{
    if (_slave == NULL) return -1;
}

int MyVirtualSpeaker::setVolume(uint16_t volume)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpMIC_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->speakerSetVolume(volume);
}

int MyVirtualSpeaker::play(EthercatAudioRawType rawData)
{
    if (_slave == NULL) return -1;
    
    ((EthercatDevice_DmpMIC_Generic*)_slave)->update();
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->speakerWrite(rawData);
}

int MyVirtualSpeaker::play(char* buf, int size)
{
    int i, bufSize;
    if (_slave == NULL) return -1;

    if (size == _bufSize) {
        memcpy((void*)rawData, (void*)buf, _bufSize);
    } else {
        bufSize = (size > _bufSize) ? _bufSize : size;
          
        for (i=0; i<bufSize; i++)
            *(((unsigned char*)rawData) + i) = buf[i];
        
        if (bufSize < _bufSize) {
            for (; i<_bufSize; i++)
                *(((unsigned char*)rawData) + i) = 0;
        }
    }
    
    ((EthercatDevice_DmpMIC_Generic*)_slave)->update();
    ((EthercatDevice_DmpMIC_Generic*)_slave)->update();
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->speakerWrite(rawData);
}

int MyVirtualSpeaker::update()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->update();
}


MyVirtualKeypad::MyVirtualKeypad() {
    _slave = NULL;
    updateCount = 0;
}

void MyVirtualKeypad::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
}

void MyVirtualKeypad::begin()
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpHID_Generic*)_slave)->keypadClear();
}

char MyVirtualKeypad::waitForKey(void)
{
    int c;
    if (_slave == NULL) return 0;
    
    while ((c = ((EthercatDevice_DmpHID_Generic*)_slave)->keypadRead()) == '\0') {
        helperYield();
        ((EthercatDevice_DmpHID_Generic*)_slave)->update();
    }

    return c; 
}

char MyVirtualKeypad::getKey(void)
{
    if (_slave == NULL) return 0; 

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->keypadRead();
}


MyVirtualLCD::MyVirtualLCD() {
    _slave = NULL;
}

void MyVirtualLCD::init(void* slave) {
    if (slave == NULL) return;

    _slave = (EthercatDevice_DmpLCD_Generic*)slave;
}

void MyVirtualLCD::begin(uint16_t lcdID) {
    if (_slave == NULL) return;
    
    _slave->lcdInit(lcdID);
}

int MyVirtualLCD::flush(int32_t timeout_ms) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdFlush(timeout_ms); // 0 is not empty, 1 is empty
}

int16_t MyVirtualLCD::width() {
    if (_slave == NULL) return 0;
    
    return _slave->lcdWidth();
}

int16_t MyVirtualLCD::height() {
    if (_slave == NULL) return 0;
    
    return _slave->lcdHeight();
}

uint8_t MyVirtualLCD::getRotation() {
    if (_slave == NULL) return 0;
    
    return _slave->lcdGetRotation();
}

int MyVirtualLCD::setRotation(uint8_t x) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetRotation(x);
}


int MyVirtualLCD::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawPixel(x, y, color);
}

int MyVirtualLCD::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawFastHLine(x, y, w, color);
}

int MyVirtualLCD::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawFastVLine(x, y, h, color);
}

int MyVirtualLCD::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawLine(x0, y0, x1, y1, color);
}

int MyVirtualLCD::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdFillRect(x, y, w, h, color);
}

int MyVirtualLCD::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawRect(x, y, w, h, color);
}

int MyVirtualLCD::fillCircle(int16_t x, int16_t y, int16_t r, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdFillCircle(x, y, r, color);
}

int MyVirtualLCD::drawCircle(int16_t x, int16_t y, int16_t r, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawCircle(x, y, r, color);
}

int MyVirtualLCD::fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdFillTriangle(x0, y0, x1, y1, x2, y2, color);
}

int MyVirtualLCD::drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawTriangle(x0, y0, x1, y1, x2, y2, color);
}

int MyVirtualLCD::fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdFillRoundRect(x, y, w, h, r, color);
}

int MyVirtualLCD::drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdDrawRoundRect(x, y, w, h, r, color);
}

int MyVirtualLCD::fillScreen(uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdFillScreen(color);
}

int MyVirtualLCD::setAddrWindow(int x1, int y1, int x2, int y2) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetAddrWindow(x1, y1, x2, y2);
}

int MyVirtualLCD::pushColors(uint16_t *data, uint8_t len, bool first) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdPushColors(data, len, first);
}


int MyVirtualLCD::setCursor(int16_t x, int16_t y) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetTextCursor(x, y);
}

int MyVirtualLCD::setTextWrap(bool wrap) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetTextWrap(wrap);
}

int MyVirtualLCD::setTextColor(uint16_t color, uint16_t background) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetTextColor(color, background);
}

int MyVirtualLCD::setTextColor(uint16_t color) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetTextColor(color);
}

int MyVirtualLCD::setTextSize(uint8_t w, uint8_t h) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetTextSize(w, h);
}

int MyVirtualLCD::setTextSize(uint8_t s) {
    if (_slave == NULL) return 0;
    
    return _slave->lcdSetTextSize(s);
}


/************************
 *     Touch Screen     *
 ************************/
 int MyVirtualLCD::touchCalibration(int flag) {
    if (_slave == NULL) return 0;
    
    return _slave->touchCalibration(flag);
}

int MyVirtualLCD::touchX(size_t point) {
    if (_slave == NULL) return 0;
    
    return _slave->touchX(point);
}

int MyVirtualLCD::touchY(size_t point) {
    if (_slave == NULL) return 0;
    
    return _slave->touchY(point);
}

int MyVirtualLCD::isTouched() {
    if (_slave == NULL) return 0;
    
    return _slave->isTouched();
}

/************************
 *        Other         *
 ************************/
/*
void MyVirtualLCD::invertDisplay(bool i) {
}


void MyVirtualLCD::drawCircleHelper(int x0, int y0, int r, unsigned char cornername, unsigned int color) {
    int16_t f     = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x     = 0;
    int16_t y     = r;

    while (x<y) {
        if (f >= 0) {
            y--;
            ddF_y += 2;
            f     += ddF_y;
        }
        x++;
        ddF_x += 2;
        f     += ddF_x;
        if (cornername & 0x4) {
            drawPixel(x0 + x, y0 + y, color);
            drawPixel(x0 + y, y0 + x, color);
        }
        if (cornername & 0x2) {
            drawPixel(x0 + x, y0 - y, color);
            drawPixel(x0 + y, y0 - x, color);
        }
        if (cornername & 0x8) {
            drawPixel(x0 - y, y0 + x, color);
            drawPixel(x0 - x, y0 + y, color);
        }
        if (cornername & 0x1) {
            drawPixel(x0 - y, y0 - x, color);
            drawPixel(x0 - x, y0 - y, color);
        }
    }
}


void MyVirtualLCD::fillCircleHelper(int x0, int y0, int r, unsigned char cornername, int delta, unsigned int color) {
    int16_t f     = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x     = 0;
    int16_t y     = r;

    while (x<y) {
        if (f >= 0) {
            y--;
            ddF_y += 2;
            f     += ddF_y;
        }
        x++;
        ddF_x += 2;
        f     += ddF_x;

        if (cornername & 0x1) {
            drawFastVLine(x0+x, y0-y, 2*y+1+delta, color);
            drawFastVLine(x0+y, y0-x, 2*x+1+delta, color);
        }
        if (cornername & 0x2) {
            drawFastVLine(x0-x, y0-y, 2*y+1+delta, color);
            drawFastVLine(x0-y, y0-x, 2*x+1+delta, color);
        }
    }
}
*/

size_t MyVirtualLCD::write(const unsigned char *buffer, size_t size) {
    if (_slave == NULL) return 0;
    
    _slave->lcdPrint("%s", buffer);
    return size;
}

size_t MyVirtualLCD::write(unsigned char c) {
    if (_slave == NULL) return 0;
    
    _slave->lcdPrint("%c", c);
    return 1;
}



MyVirtualLcm::MyVirtualLcm() {
    _slave = NULL;
    updateCount = 0;
}

void MyVirtualLcm::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
}

void MyVirtualLcm::begin(void)
{
    if (_slave == NULL) return;
}

void MyVirtualLcm::home(void)
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpHID_Generic*)_slave)->lcmGotoXY(1, 1);
}

void MyVirtualLcm::setCursor(uint8_t x, uint8_t y)
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpHID_Generic*)_slave)->lcmGotoXY(x, y);
}

size_t MyVirtualLcm::write(uint8_t data)
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->lcmWrite(data);
}

void MyVirtualLcm::clear()
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpHID_Generic*)_slave)->lcmClear();
}


MyVirtualMicrophone::MyVirtualMicrophone() {
    _slave = NULL;
    updateCount = 0;
    _bufSize = 256;
}

void MyVirtualMicrophone::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
    memset(rawData, 0, sizeof(rawData));
}

int MyVirtualMicrophone::begin(void)
{
    if (_slave == NULL) return -1;
}

int MyVirtualMicrophone::setGain(uint16_t gain0, uint16_t gain1)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpMIC_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->microphoneSetGain(gain0, gain1);
}

int MyVirtualMicrophone::record(EthercatAudioRawType rawData)
{
    if (_slave == NULL) return -1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpMIC_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->microphoneRead(rawData);
}

int MyVirtualMicrophone::record(char* buf, int size)
{
    if (_slave == NULL || size > _bufSize) return -1;
    
    int bufSize = (size > _bufSize) ? _bufSize : size;
    
    ((EthercatDevice_DmpMIC_Generic*)_slave)->update();
    
    if (((EthercatDevice_DmpMIC_Generic*)_slave)->microphoneRead(rawData) == 0) {
        for (int i=0; i<bufSize; i++)
            buf[i] = *(((unsigned char*)rawData) + i);
    } else
        return -2;
    
    return bufSize;
}

int MyVirtualMicrophone::update()
{
    if (_slave == NULL) return -1;
    
    return ((EthercatDevice_DmpMIC_Generic*)_slave)->update();
}



MyVirtualMpg::MyVirtualMpg() {
    _slave = NULL;
    updateCount = 0;
}

void MyVirtualMpg::init(void * slave)
{
    if (slave == NULL) return;
    
    _slave = slave;
    prev_time = millis();
    prev_val = 0;
    dir = 1;
}

void MyVirtualMpg::begin()
{
    prev_time = millis();
    prev_val = 0;
}

void MyVirtualMpg::setDigitalFilter(unsigned long time_us)
{
    if (_slave == NULL) return;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    ((EthercatDevice_DmpHID_Generic*)_slave)->mpgSetNoiseFilter(time_us);
}

int MyVirtualMpg::write(unsigned long data)
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgWriteEncoder(data);
}

int MyVirtualMpg::writeRaw(unsigned long data)
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgWriteEncoderRaw(data);
}

int MyVirtualMpg::read()
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgReadEncoder();
}

int MyVirtualMpg::readRaw()
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgReadEncoderRaw();
}

int MyVirtualMpg::currentAxis()
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgReadAxis();
}

int MyVirtualMpg::currentRatio()
{
    if (_slave == NULL) return 0; 

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgReadRatio();
}

bool MyVirtualMpg::isEnabled()
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgReadEnableSwitch() > 0 ? true : false;
}

bool MyVirtualMpg::isEmergencyStop()
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    return ((EthercatDevice_DmpHID_Generic*)_slave)->mpgReadEmergencyStop() > 0 ? true : false;
}

int MyVirtualMpg::readIncrement()
{
    int now_val, diff_val; 

    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    now_val = read();
    diff_val = now_val - prev_val;
    prev_val = now_val;

    return diff_val;
}

double MyVirtualMpg::readVelocity()
{
    int now_val, diff_val;
    unsigned long now_time, diff_time;

    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    now_val = read();
    now_time = millis(); 

    diff_val = now_val - prev_val; 
    if (diff_val == 0) return 0;
    diff_time = now_time - prev_time; 
    if (diff_time == 0) return 0;

    prev_val = now_val; 
    prev_time = now_time; 

    return (double)diff_val / ((double)diff_time / 1000.0); // unit: second
}

int MyVirtualMpg::invertDirection(void)
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); ((EthercatDevice_DmpHID_Generic*)_slave)->update(); }
    
    if (dir == 1) {
        ((EthercatDevice_DmpHID_Generic*)_slave)->mpgInvertEncoderDirection(true);
        dir = -1;
    } else {
        ((EthercatDevice_DmpHID_Generic*)_slave)->mpgInvertEncoderDirection(false);
        dir = 1;
    }
    return dir; 
}

void MyVirtualMpg::attachInterrupt(void (*isr)(int))
{
    if (_slave == NULL) return;

    ((EthercatDevice_DmpHID_Generic*)_slave)->mpgSetCallback(isr);
}

void MyVirtualMpg::detachInterrupt()
{
    if (_slave == NULL) return;

    ((EthercatDevice_DmpHID_Generic*)_slave)->mpgSetCallback(NULL);
}


static int HID_update(void* slave)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->update();
}

static int HID_uartSetBaud(void* slave, int dev, int baudrate)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartSetBaud(dev, baudrate);
}

static int HID_uartSetFormat(void* slave, int dev, int config)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartSetFormat(dev, config);
}

static size_t HID_uartWrite(void* slave, int dev, uint8_t value)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartWrite(dev, value);
}

static size_t HID_uartSend(void* slave, int dev, uint8_t* buf, size_t size)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartSend(dev, buf, size);
}

static int HID_uartRead(void* slave, int dev)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartRead(dev);
}

static int HID_uartQueryRxQueue(void* slave, int dev)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartQueryRxQueue(dev);
}

static int HID_uartClearTxQueue(void* slave, int dev)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartClearTxQueue(dev);
}

static int HID_uartClearRxQueue(void* slave, int dev)
{
    return ((EthercatDevice_DmpHID_Generic*)slave)->uartClearRxQueue(dev);
}


MyVirtualSerial::MyVirtualSerial() {
    _slave = NULL;
    updateCount = 0;
    peek_stored = false;
    peek_val = -1;
}

void MyVirtualSerial::init(void * slave, int device, PSF* psf)
{
    if (slave == NULL) return;
    
    _slave = slave;
    dev = device;
    priv = (PSF*)malloc(sizeof(PSF));
    
    if (psf != NULL) {
        priv->update = psf->update;
        priv->uartSetBaud = psf->uartSetBaud;
        priv->uartSetFormat = psf->uartSetFormat;
        priv->uartWrite = psf->uartWrite;
        priv->uartSend = psf->uartSend;
        priv->uartRead = psf->uartRead;
        priv->uartQueryRxQueue = psf->uartQueryRxQueue;
        priv->uartClearTxQueue = psf->uartClearTxQueue;
        priv->uartClearRxQueue = psf->uartClearRxQueue;
    } else {
        priv->update = HID_update;
        priv->uartSetBaud = HID_uartSetBaud;
        priv->uartSetFormat = HID_uartSetFormat;
        priv->uartWrite = HID_uartWrite;
        priv->uartSend = HID_uartSend;
        priv->uartRead = HID_uartRead;
        priv->uartQueryRxQueue = HID_uartQueryRxQueue;
        priv->uartClearTxQueue = HID_uartClearTxQueue;
        priv->uartClearRxQueue = HID_uartClearRxQueue;
    }
}

int MyVirtualSerial::begin(int baudrate, int config)
{
    int _baud[9] = {2400, 4800, 9600, 14400, 19200, 28800, 38400, 57600, 115200};
    int i, diff1, diff2, ret = 0; 
    if (_slave == NULL) return -1; 

    for (i = 0; i < 9; i++) {
        if (baudrate >= _baud[i]) continue; 
        diff1 = abs(baudrate - _baud[i - 1]); 
        diff2 = abs(_baud[i] - baudrate); 
        if (diff2 > diff1) baudrate = _baud[i - 1]; 
        else if (diff1 > diff2) baudrate = _baud[i]; 
        break; 
    }
    if (i == 9) baudrate = 115200;
    
    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }

    if (priv->uartSetBaud(_slave, dev, baudrate) < 0)
        return -1;
    if (priv->uartSetFormat(_slave, dev, config) < 0)
        return -1;

    return baudrate;
}

size_t MyVirtualSerial::write(uint8_t value)
{
    if (_slave == NULL) return 1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }
    
    return priv->uartWrite(_slave, dev, value);
}

size_t MyVirtualSerial::write(const uint8_t* buf, size_t size)
{
    if (_slave == NULL || size <= 0) return 1;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }
    
    return priv->uartSend(_slave, dev, (uint8_t*)buf, size);
}

int MyVirtualSerial::read()
{
    int c;
    if (_slave == NULL) return -1;

    if(peek_stored == true)
	{
		peek_stored = false;
		return peek_val;
	}
    else
    {
        updateCount++;
        if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }
        c = priv->uartRead(_slave, dev);
        return (c == 0xFFFF) ? -1 : c;
    }
}

int MyVirtualSerial::available()
{
    if (_slave == NULL) return 0;

    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }
    
    return priv->uartQueryRxQueue(_slave, dev);
}

int MyVirtualSerial::peek()
{
    if (_slave == NULL) return -1;

    if(peek_stored == true)
		return peek_val;
    else {
        updateCount++;
        if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }
        if ((peek_val = read()) == 0xFFFF) {
            peek_val = -1;
            return -1;
        }
        peek_stored = true;
        return peek_val;
    }
}

void MyVirtualSerial::flush(int w) {
    if (_slave == NULL) return;
    
    updateCount++;
    if (updateCount > COUNTMAX) { updateCount = 0; helperYield(); priv->update(_slave); }
    
    if (w == 0)
        priv->uartClearTxQueue(_slave, dev);
    else
        priv->uartClearRxQueue(_slave, dev);
}


// BarCode Scanner
enum OperationMode {
    ETHERCAT = 0,
    HWSERIAL,
    NOSETMODE
};

char terminal_comm[] = "\x16Y\rTERMID?.";
char trigger_comm[] = "\x16T\r";
char untrigger_comm[] = "\x16U\r";
char beep_error_comm[] = "\x16\x07\x65\r";
char beep_success_comm[] = "\x16\x07\r";
char reset_comm[] = "\x16M\rRESET_";

/*
"!" is try and value is apply immediately, but be clear after reboot barcode scanner, you will set them again.
"." is writing into flash and apply value whatever any time. You don't need to set them again.
*/
char enable_ACK[] = "\x16M\r232ACK1!"; // 2-19 page
char disable_ACK[] = "\x16M\r232ACK0!"; // 2-19 page
char timeout_ACK[] = "\x16M\r232LPT0!"; // 1 ms
char enable_BiopticACK[] = "\x16M\r232NAK1!"; // 2-20 page
char disable_BiopticACK[] = "\x16M\r232NAK0!"; // 2-20 page
char timeout_BiopticACK[] = "\x16M\r232DLK1!"; // 1 ms
char enable_ManualTrigerMode[] = "\x16M\rPAPHHF!"; // 3-5 page
char set_SerialReadTimeOut[] = "\x16M\rTRGSTO30000!"; // 10-8 page
char menuCommandSave[] = "\x16M\rMNUSAV"; // 3-5 page
char menuCommandDiscard[] = "\x16M\rMNUABT"; // 3-5 page
char add_suffix_CR[] = "\x16M\rVSUFCR!";
char beeperOn[]  = "\x16M\rBEPBEP1!";
char beeperOff[] = "\x16M\rBEPBEP0!";

#define INBUFF_SIZE    (8912)

BarcodeScanner::BarcodeScanner() {
    serialport = NULL;
    _Mode = NOSETMODE;
    _state = INIT;
    _tst = 0;
}

BarcodeScanner::BarcodeScanner(BarcodeDevice dev, SerialInterface &sp) {
    if (dev == HONEYWELL_N4680 || dev == HONEYWELL_HF521) {
        serialport = &sp;
    } else
        serialport = NULL;
    _Mode = ETHERCAT;
    _state = INIT;
    _tst = 0;
}

#define SCANTIMEOUT    (30000) // Note: same as "set_SerialReadTimeOut"

bool BarcodeScanner::begin(BarcodeDevice dev, SerialInterface &sp, unsigned long triggerInterval, unsigned int new_baud) {

    if (dev == HONEYWELL_N4680 || dev == HONEYWELL_HF521) {
        // if (new_baud == DEFAULT_BAUD) sp.begin(115200);
        // else if (new_baud > 50) sp.begin(new_baud);
        
        serialport = &sp;
        _Mode = ETHERCAT;
        
        _buf = (char*)malloc(sizeof(char) * INBUFF_SIZE);
        if (_buf == NULL) {
            Serial.println("ERROR: alloc internal buffer fail");
            return false;
        }
        
        // Step 1 : set Serial Read TimeOut
        int i = 0;
        sp.print(set_SerialReadTimeOut);
        for (i = 0; i < INBUFF_SIZE; i++) _buf[i] = '\0';
        int c = sp.readBytesUntil(0x06, _buf, INBUFF_SIZE); // 0x06 is ACK
        if (c > 0) {
            _buf[c] = '!'; sp.read(); // read again. To clear '!' in fifo
            _buf[c+1] = '\0';
        }
        for (i = 0; _buf[i] == '\0'; i++); // skip '\0' in _buf
        if (strcmp(&_buf[i], &set_SerialReadTimeOut[3]) != 0) {
            printf("_buf=%s\n", &_buf[i]);
            printf("command=%s\n", &set_SerialReadTimeOut[3]);
            Serial.print("ERROR: ");
            Serial.println(&_buf[i]);
            return false;
        }
        // Step 2 : add suffix char, here is '\r'
        sp.print(add_suffix_CR);
        for (int i = 0; i < INBUFF_SIZE; i++) _buf[i] = '\0';
        c = sp.readBytesUntil(0x06, _buf, INBUFF_SIZE); // 0x06 is ACK
        if (c > 0) {
            _buf[c] = '!'; sp.read(); // read again. To clear '!' in fifo
            _buf[c+1] = '\0';
        }
        if (strcmp(_buf, &add_suffix_CR[3]) != 0) {
            printf("_buf=%s\n", &_buf[1]);
            printf("command=%s\n", &add_suffix_CR[3]);
            Serial.print("ERROR: ");
            Serial.println(_buf);
            return false;
        }
        
        _state = IDLE;
        _triIv = triggerInterval;
        _trt = _tst = millis();
    } else
        return false;
    
    return true;
}

bool BarcodeScanner::begin(unsigned long triggerInterval) {
    if (serialport == NULL) return false;
    
    _buf = (char*)malloc(sizeof(char) * INBUFF_SIZE);
    if (_buf == NULL) {
        Serial.println("ERROR: alloc internal buffer fail");
        return false;
    }
    
    // Step 1 : set Serial Read TimeOut
    int i = 0;
    serialport->print(set_SerialReadTimeOut);
    for (i = 0; i < INBUFF_SIZE; i++) _buf[i] = '\0';
    int c = serialport->readBytesUntil(0x06, _buf, INBUFF_SIZE); // 0x06 is ACK
    if (c > 0) {
        _buf[c] = '!'; serialport->read(); // read again. To clear '!' in fifo
        _buf[c+1] = '\0';
    }
    for (i = 0; _buf[i] == '\0'; i++); // skip '\0' in _buf
    if (strcmp(&_buf[i], &set_SerialReadTimeOut[3]) != 0) {
        printf("_buf=%s\n", &_buf[i]);
        printf("command=%s\n", &set_SerialReadTimeOut[3]);
        Serial.print("ERROR: ");
        Serial.println(&_buf[i]);
        return false;
    }
    // Step 2 : add suffix char, here is '\r'
    serialport->print(add_suffix_CR);
    for (int i = 0; i < INBUFF_SIZE; i++) _buf[i] = '\0';
    c = serialport->readBytesUntil(0x06, _buf, INBUFF_SIZE); // 0x06 is ACK
    if (c > 0) {
        _buf[c] = '!'; serialport->read(); // read again. To clear '!' in fifo
        _buf[c+1] = '\0';
    }
    if (strcmp(_buf, &add_suffix_CR[3]) != 0) {
        printf("_buf=%s\n", &_buf[1]);
        printf("command=%s\n", &add_suffix_CR[3]);
        Serial.print("ERROR: ");
        Serial.println(_buf);
        return false;
    }
    
    _state = IDLE;
    _triIv = triggerInterval;
    _trt = _tst = millis();
}

// void BarcodeScanner::terminal() {
//     if (_Mode == ETHERCAT) {
//         MyVirtualSerial* eva = (MyVirtualSerial*)serialport;
//         eva->print(terminal_comm);
//     } else if (_Mode == HWSERIAL) {
//         HardwareSerial* hs = (HardwareSerial*)serialport;
//         hs->print(terminal_comm);
//     }
// }

void BarcodeScanner::sendCommand(char* command) {
    serialport->print(command);
}

void BarcodeScanner::triggerScan() {
    if (_state == INIT || serialport == NULL) return;
    
    if ((millis() - _trt) < _triIv) return;
    _trt = millis();
    
    if (_state == IDLE) {
        
        sendCommand(trigger_comm);
        
        _state = SCANNING;
    } else if (_state == SCANNING && (millis() - _tst) > SCANTIMEOUT) {
        _tst = millis();
        _state = IDLE;
    }
}

void BarcodeScanner::stopScan() {
    if (_state == IDLE || _state == INIT || serialport == NULL) return;
    
    _state = IDLE;
    
    sendCommand(untrigger_comm);
}

void BarcodeScanner::command(char* command) {
    if (command == NULL || _state == INIT || serialport == NULL) return;
    
    sendCommand(command);
}

void BarcodeScanner::enableBeep() {
    if (serialport == NULL || _state == INIT) return;
    
    sendCommand(beeperOn);
}

void BarcodeScanner::disableBeep() {
    if (serialport == NULL || _state == INIT) return;
    
    sendCommand(beeperOff);
}

int BarcodeScanner::available() {
    int c = 0;
    
    triggerScan();

    if (_state == SCANNING) {
        c = serialport->available(); // call update() and yield() in SerialEVA class.
    }
    
    return c;
}

int BarcodeScanner::read() {
    int c = '\0';
    
    if (available() > 0) {
        c = serialport->read(); // call update() and yield() in SerialEVA class.
        // printf("%c", c);
        if (c == '\r') { _state = IDLE; printf("\n"); }
    }
    
    return c;
}

int BarcodeScanner::readLine(char* buf, int size) {
    int c = 0;
    if (buf == NULL || size <= 0) return 0;

    if (available() > 0) {
        for (int i = 0; i < size; i++) buf[i] = '\0';
        
        while (serialport->peek() == 0) serialport->read();
        c = serialport->readBytesUntil('\r', buf, size); // call update() and yield() in SerialEVA class.

        _state = IDLE;
    }
    
    return c;
}

char* BarcodeScanner::readLine() {
    int c = 0;
    
    if (available() > 0) {
        for (int i = 0; i < INBUFF_SIZE; i++) _buf[i] = '\0';

        while (serialport->peek() == 0) serialport->read();
        c = serialport->readBytesUntil('\r', _buf, INBUFF_SIZE); // call update() and yield() in SerialEVA class.

        _state = IDLE;
    }
    
    if (_state == IDLE) return _buf;
    
    return NULL;
}



// ForceSensor
#define FBMOD    (LITTLE_END)

_ForceSensor::_ForceSensor(unsigned long timeout) {
    serialport = NULL;
    _FMode = F_NOSETMODE;
    _state = FSIDLE;
    _timeout = timeout;
    _Mx = -1;
    _My = -1;
    _Fz = -1;
    _F0 = -1;
    _F1 = -1;
    _F2 = -1;
    _id = -1;
    _baudIdx = -1;
    _newid = -1;
    _footLength = 0.0;
    _footWidth = 0.0;
    _begined = false;
    pre_command = NO_FCMD;
    _Mode = SLAVE_MODE;
    _refreshRate = 0x14; // refresh rate default: 20ms
}

_ForceSensor::_ForceSensor(ForceSensorDevice dev, SerialInterface &sp, unsigned long timeout) {
    if (dev == DM320) {
        serialport = &sp;
    } else
        serialport = NULL;
    
    _FMode = F_ETHERCAT;
    _state = FSIDLE;
    _timeout = timeout;
    _Mx = -1;
    _My = -1;
    _Fz = -1;
    _F0 = -1;
    _F1 = -1;
    _F2 = -1;
    _id = -1;
    _baudIdx = -1;
    _newid = -1;
    _footLength = 0.0;
    _footWidth = 0.0;
    _begined = false;
    pre_command = NO_FCMD;
    _Mode = SLAVE_MODE;
    _refreshRate = 0x14; // refresh rate default: 20ms
}

static bool isFSCheckSumOK(unsigned char* buf, int len) {
    unsigned char chksum = 0;
    for (int i=0; i<(len-1); i++)
        chksum += buf[i];
    if (chksum == buf[len-1]) return true;
    return false;
}

static unsigned char getFSCheckSum(unsigned char* buf, int len) {
    unsigned char chksum = 0;
    for (int i=4; i<len; i++)
        chksum += buf[i];
    return chksum;
}

float bytesToFloat(char b0, char b1, char b2, char b3) {
    float2byte data;
    
    if (FBMOD == LITTLE_END) {
        data.bytes[0] = b0;
        data.bytes[1] = b1;
        data.bytes[2] = b2;
        data.bytes[3] = b3;
    } else {
        data.bytes[0] = b3;
        data.bytes[1] = b2;
        data.bytes[2] = b1;
        data.bytes[3] = b0;
    }
    
    return data.value;
}

void _ForceSensor::_handleData() {
    // _recvBuf[0] 總是 command
    int cmd = _recvBuf[0];
    if (cmd == FCMD_SET_ID) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = true;
            Serial.println("Set new ID OK.");
        } else {
            _result = false;
            Serial.println("Error: Set new ID NG.");
        }
    } else if (cmd == FCMD_SET_BAUD) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = true;
            Serial.println("Set new baudrate OK.");
        } else {
            _result = false;
            Serial.println("Error: Set new baudrate NG.");
        }
    } else if (cmd == FCMD_RESET) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = true;
            Serial.println("Reset OK.");
        } else {
            _result = false;
            Serial.println("Error: Reset NG.");
        }
    } else if (cmd == FCMD_SET_FOOTSIZE) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = true;
            Serial.println("Set the foot size OK.");
        } else {
            _result = false;
            Serial.println("Error: Set the foot size NG.");
        }
    } else if (cmd == FCMD_GET_FOOTSIZE) {
        _footLength = bytesToFloat(_recvBuf[1], _recvBuf[2], _recvBuf[3], _recvBuf[4]);
        _footWidth  = bytesToFloat(_recvBuf[5], _recvBuf[6], _recvBuf[7], _recvBuf[8]);
        _result = true;
    } else if (cmd == FCMD_GET_FORCEDATA) {
        _Fz = bytesToFloat(_recvBuf[1], _recvBuf[2], _recvBuf[3], _recvBuf[4]);
        _Mx = bytesToFloat(_recvBuf[5], _recvBuf[6], _recvBuf[7], _recvBuf[8]);
        _My = bytesToFloat(_recvBuf[9], _recvBuf[10], _recvBuf[11], _recvBuf[12]);
        _result = true;
    } else if (cmd == FCMD_GET_RAWDATA) {
        _F0 = bytesToFloat(_recvBuf[1], _recvBuf[2], _recvBuf[3], _recvBuf[4]);
        _F1 = bytesToFloat(_recvBuf[5], _recvBuf[6], _recvBuf[7], _recvBuf[8]);
        _F2 = bytesToFloat(_recvBuf[9], _recvBuf[10], _recvBuf[11], _recvBuf[12]);
        _result = true;
    }
}

bool _ForceSensor::_si_update() {
    
    if (_state == FSIDLE) {
        serialport->write(_commandBuf, _commLen);
        _state = FSREADY1;
        _t = millis();
    } else if (_state == FSREADY1) {
        while (serialport->available() > 0 && serialport->peek() != _commandBuf[0]) serialport->read();
        if (serialport->peek() == _commandBuf[0]) {
            _state = FSREADY2;
            _t = millis();
        } else if ((millis() - _t) > _timeout) {
            _state = FSIDLE;
            _result = false;
            Serial.println("state FSREADY1 Timeout!");
        } 
    } else if (_state == FSREADY2) {
        if (serialport->available() >= 3) { // 確保一定是收到真 ACK 3 bytes : 0x55 0xAA (ID)
            if (serialport->read() == _commandBuf[0] && serialport->read() == _commandBuf[1] && serialport->read() == _id) {
                _state = FSRECV1;
                _t = millis();
            } else {
                _state = FSIDLE;
                _result = false;
            }
        } else if ((millis() - _t) > _timeout) {
            _state = FSIDLE;
            _result = false;
            Serial.println("state FSREADY2 Timeout!");
        } 
    } else if (_state == FSRECV1) {
        if (serialport->available() > 0) {
            _recvlen = serialport->read();
            _t = millis();
            _state = FSRECV2;
        } else if ((millis() - _t) > _timeout) {
            _state = FSIDLE;
            _result = false;
            Serial.println("state FSRECV1 Timeout!");
        } 
    } else if (_state == FSRECV2) {
        if (serialport->available() >= _recvlen) {
            for (int i=0; i<_recvlen; i++) _recvBuf[i] = serialport->read(); // 先全部放進內部 buf
            // 開始處理數據，_recvBuf[0] 是 command，可以跳過
            if (!isFSCheckSumOK(_recvBuf, _recvlen)) {
                _state = FSIDLE;
                _result = false;
                Serial.println("Check sum error\n");
            } else {
                // Check Sum 正確後
                _handleData();
            }
            
            _state = FSIDLE;
        } else if ((millis() - _t) > _timeout) {
            _state = FSIDLE;
            _result = false;
            Serial.println("state FSRECV2 Timeout!");
        }
    }
    
    if (_state != FSIDLE)
        return true; // Working...

    return false;
}

bool _ForceSensor::update() { // 最後加入 pre_command != NO_FCMD 讓 update() 可以在外部無限呼叫(在沒有命令的情況下)
    bool ret = false;
    
    if (pre_command != NO_FCMD) {
        ret = _si_update();
    } else
        return false;
    
    if(!ret) {
        pre_command = NO_FCMD;
        return false; // Complete
    }
    
    return true; // Working...
}

bool _ForceSensor::begin(ForceSensorDevice dev, SerialInterface &sp, int id, unsigned int new_baud) {

    if (dev == DM320) {
        // if (new_baud == DEFAULT_BAUD) sp.begin(115200);
        // else if (new_baud > 50) sp.begin(new_baud);
        
        serialport = &sp;
        
        _FMode = F_HWSERIAL;
        _commandBuf = (unsigned char*)malloc(256);
        _recvBuf = (unsigned char*)malloc(256);
        if (_commandBuf == NULL || _recvBuf == NULL) return false;
        
        if (id != -1)
            _id = id;
        _state = FSIDLE;
        
        unsigned long t = millis();
        while ((millis() - t) < 500) sp.available(); // call update() for 500ms
        while (sp.available()) sp.read(); // clear ALL recv date
    
        _begined = true;
    } else
        return false;
    
    return true;
}

bool _ForceSensor::begin(int id) {
    if (_FMode == F_NOSETMODE) return false;
    
    if (serialport != NULL) {
        _commandBuf = (unsigned char*)malloc(256);
        _recvBuf = (unsigned char*)malloc(256);
        if (_commandBuf == NULL || _recvBuf == NULL) return false;
        
        if (id != -1)
            _id = id;
        _state = FSIDLE;
        
        unsigned long t = millis();
        while ((millis() - t) < 500) serialport->available(); // call update() for 500ms
        while (serialport->available()) serialport->read(); // clear ALL recv date
    
        _begined = true;
    } else
        return false;

    return true;
}

bool _ForceSensor::reset(void) {
    if (!_begined) return 0;
    while (pre_command != NO_FCMD) update(); // 等之前的命令做完或者 timeout
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = _id;
    _commandBuf[3] = 2;
    _commandBuf[4] = FCMD_RESET;
    _commandBuf[5] = FCMD_RESET; // 因為內容只有 1 byte，所以 checksum  剛好等於內容自己，不用計算
    _commLen = 6;
    pre_command = FCMD_RESET;
    _result = false;
    while (update());
    
    return _result;
}

bool _ForceSensor::setNewID(int newid) { // 總是 block funciton
    if (!_begined) return false;
    if (newid >= 0 && newid != _id) _newid = newid; else return false;
    while (pre_command != NO_FCMD) update(); // 等之前的命令做完或者 timeout
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = _id;
    _commandBuf[3] = 3;
    _commandBuf[4] = FCMD_SET_ID;
    _commandBuf[5] = _newid;
    _commandBuf[6] = getFSCheckSum(_commandBuf, 6);
    _commLen = 7;
    
    pre_command = FCMD_SET_ID;
    _result = false;
    while (update());
    if (_result)
        _id = _newid;
    
    return _result;
}

bool _ForceSensor::setFootSize(unsigned long length, unsigned long width) { // 總是 block funciton
    if (!_begined) return false;
    while (pre_command != NO_FCMD) update(); // 等之前的命令做完或者 timeout
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = _id;
    _commandBuf[3] = 10;
    _commandBuf[4] = FCMD_SET_FOOTSIZE;
    _commandBuf[5] = *((unsigned char*)(&length) + 0);
    _commandBuf[6] = *((unsigned char*)(&length) + 1);
    _commandBuf[7] = *((unsigned char*)(&length) + 2);
    _commandBuf[8] = *((unsigned char*)(&length) + 3);
    _commandBuf[9] = *((unsigned char*)(&width) + 0);
    _commandBuf[10] = *((unsigned char*)(&width) + 1);
    _commandBuf[11] = *((unsigned char*)(&width) + 2);
    _commandBuf[12] = *((unsigned char*)(&width) + 3);
    _commandBuf[13] = getFSCheckSum(_commandBuf, 13);
    _commLen = 14;
    
    pre_command = FCMD_SET_FOOTSIZE;
    _result = false;
    while (update());
    
    return _result;
}

bool _ForceSensor::getFootSize(float* length, float* width) { // 總是 block funciton
    if (!_begined) return false;
    while (pre_command != NO_FCMD) update(); // 等之前的命令做完或者 timeout
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = _id;
    _commandBuf[3] = 2;
    _commandBuf[4] = FCMD_GET_FOOTSIZE;
    _commandBuf[5] = FCMD_GET_FOOTSIZE;
    _commLen = 6;
    
    pre_command = FCMD_GET_FOOTSIZE;
    _result = false;
    while (update());
    
    if (_result) {
        *length = _footLength;
        *width = _footWidth;
    }
    
    return _result;
}
/*
void _ForceSensor::autoCalibration(void) {
    while (update(FCMD_REFIX));
}

void _ForceSensor::setMasterMode(void) {
    _Mode = MASTER_MODE;
    while (update(FCMD_SET_MODE));
    while (update(FCMD_RESET));
}

void _ForceSensor::setRefreshRate(unsigned char t) {
    if (t < 10 || t > 100) {
        Serial.println("refresh rate is >= 10ms and <= 100ms");
        printf("refresh rate is >= 10ms and <= 100ms");
        return;
    }
    
    _refreshRate = t;
    while (update(FCMD_REF_RATE));
}
*/
static int fsbauds[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200}; //, 230400, 460800, 921600, 1000000, 1200000, 1500000, 2000000, 3000000, 6000000};
bool _ForceSensor::setBaudrate(int newBaud) { // 總是 block funciton
    if (!_begined) return false;
    while (pre_command != NO_FCMD) update(); // 等之前的命令做完或者 timeout
    
    int index = -1;
    int bLen = sizeof(fsbauds)/sizeof(int);
    for (int i=0; i<bLen; i++) {
        if (newBaud == fsbauds[i]) {
            index = i;
            break;
        }
    }
    if (index == -1) return false;
    if (index != _baudIdx) _baudIdx = index; else return false;
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = _id;
    _commandBuf[3] = 3;
    _commandBuf[4] = FCMD_SET_BAUD;
    _commandBuf[5] = _baudIdx;
    _commandBuf[6] = getFSCheckSum(_commandBuf, 6);
    _commLen = 7;
    
    pre_command = FCMD_SET_BAUD;
    _result = false;
    while (update());

    // _commandBuf[0] = 0x55;
    // _commandBuf[1] = 0xAA;
    // _commandBuf[2] = _id;
    // _commandBuf[3] = 2;
    // _commandBuf[4] = FCMD_RESET;
    // _commandBuf[5] = FCMD_RESET;
    // _commLen = 6;
    // pre_command = FCMD_RESET;
    // _result = false;
    // while (update());
    
    return _result;
}

// 需要在背景更新的命令 : FCMD_GET_FORCEDATA 和 FCMD_GET_RAWDATA，兩者會一直交換取得
void _ForceSensor::refresh(bool block) {
    static bool change_get_f012_FzMxMy = false;
    if (pre_command == NO_FCMD) {
        if (change_get_f012_FzMxMy) {
            _commandBuf[0] = 0x55;
            _commandBuf[1] = 0xAA;
            _commandBuf[2] = _id;
            _commandBuf[3] = 2;
            _commandBuf[4] = FCMD_GET_FORCEDATA;
            _commandBuf[5] = FCMD_GET_FORCEDATA;
            _commLen = 6;
            pre_command = FCMD_GET_FORCEDATA;
        } else {
            _commandBuf[0] = 0x55;
            _commandBuf[1] = 0xAA;
            _commandBuf[2] = _id;
            _commandBuf[3] = 2;
            _commandBuf[4] = FCMD_GET_RAWDATA;
            _commandBuf[5] = FCMD_GET_RAWDATA;
            _commLen = 6;
            pre_command = FCMD_GET_RAWDATA;
        }
        change_get_f012_FzMxMy = !change_get_f012_FzMxMy;
        update();
        if (block) while(update());
    } else
        update();
}

double _ForceSensor::getMx(bool block) {
    if (!_begined) return 0;
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    refresh(block);
    
    if (_Mx == -1) return 0.0;
    
    return _Mx;
}

double _ForceSensor::getMy(bool block) {
    if (!_begined) return 0;
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    refresh(block);
    
    if (_My == -1) return 0.0;
    
    return _My;
}

double _ForceSensor::getFz(bool block) {
    if (!_begined) return 0;
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    refresh(block);
    
    if (_Fz == -1) return 0;

    return _Fz;
}

double _ForceSensor::getF0Raw(bool block) {
    if (!_begined) return 0;
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    refresh(block);
    
    if (_F0 == -1) return 0.0;
    
    return _F0;
}

double _ForceSensor::getF1Raw(bool block) {
    if (!_begined) return 0;
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    refresh(block);
    
    if (_F1 == -1) return 0.0;
    
    return _F1;
}

double _ForceSensor::getF2Raw(bool block) {
    if (!_begined) return 0;
    
    if (_Mode == MASTER_MODE) {
        _state = FSREADY1;
        _t = millis();
    }
    
    refresh(block);
    
    if (_F2 == -1) return 0.0;
    
    return _F2;
}

_ForceSensor ForceSensor(1000);



// JoyStick
// 命令 2 : 設置搖桿地址
unsigned char addrCommand[] = {0xAF, 0x0d, 0x00, 0x00, 0x00, 0x01, 0xF5};

// 命令 3 : 復位搖桿 (地址 0 是 reset 全部搖桿)
unsigned char resetCommand[] = {0xAF, 0x15, 0x00, 0x00, 0x00, 0x00, 0xF5};

// 命令 4 : 校正搖桿中心點位置
unsigned char refixCommand[] = {0xAF, 0x09, 0x00, 0x00, 0x00, 0x00, 0xF5};

// 命令 5 : 通信種類選擇
#define CANBUS          (0x00)
#define RS232           (0x01)
#define RS422           (0x02)
#define RS485           (0x03)
#define RS485_MODBUS    (0x04)
unsigned char protocolCommand[] = {0xAF, 0x05, 0x01, 0x00, 0x00, 0x00, 0xF5};

// 命令 6 : 刷新率設置
unsigned char refreshCommand[] = {0xAF, 0x11, 0x00, 0x00, 0x00, 0x14, 0xF5}; // 20ms

// 命令 7 : 設置主從通信模式
#define MASTER_MODE    (0)
#define SLAVE_MODE     (1)
unsigned char modeCommand[] = {0xAF, 0x08, 0x00, 0x00, 0x00, 0x01, 0xF5};

// 命令 8 : 查詢設備訊息
unsigned char infoCommand[] = {0xAF, 0x20, 0x00, 0x00, 0x00, 0x00, 0xF5};

// 命令 9 : 調整 Baudrate
static int jsbauds[] = {9600, 19200, 57600, 115200, 2400, 4800};
unsigned char baudCommand[] = {0xAF, 0x0B, 0x00, 0x00, 0x00, 0x00, 0xF5}; // 9600

// 命令 10 : 取得所有狀態 (只有在 Slave 下這個指令才有效)
unsigned char stateCommand[] = {0xAF, 0x07, 0x00, 0x00, 0x00, 0x00, 0xF5};

_3DJoystick::_3DJoystick(unsigned long timeout) {
    serialport = NULL;
    _Mode = J_NOSETMODE;
    _state = JSIDLE;
    _timeout = timeout;
    _X = -1;
    _Y = -1;
    _Z = -1;
    _addr = -1;
    _btnPressed = _begined = false;
    pre_command = NO_JCMD;
    _JMode = SLAVE_MODE;
    _refreshRate = 0x14; // refresh rate default: 20ms
}

_3DJoystick::_3DJoystick(JoystickDevice dev, SerialInterface &sp, unsigned long timeout) {
    if (dev == SMC30D1) {
        serialport = &sp;
    } else
        serialport = NULL;
    
    _Mode = J_HWSERIAL;
    _state = JSIDLE;
    _timeout = timeout;
    _X = -1;
    _Y = -1;
    _Z = -1;
    _addr = -1;
    _btnPressed = _begined = false;
    pre_command = NO_JCMD;
    _JMode = SLAVE_MODE;
    _refreshRate = 0x14; // refresh rate default: 20ms
}

bool _3DJoystick::_si_update(JoystickCommand command) {
    
    switch (command) {
    case JCMD_SET_ADDR:
        if (_state == JSIDLE) {
            addrCommand[5] = _addr;
            serialport->write(addrCommand, sizeof(addrCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xAA) serialport->read();
            if (serialport->available() >= 3) { // 確保一定是收到真 ACK 3 bytes : 0xAA 0x55 0xAF
                while (serialport->available()) serialport->read(); // 這個指令會回傳一堆 不是標準 3 Bytes ACK，所以收到空為止
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Set Joystick Address Timeout!");
            }                
        }
        break;
    case JCMD_REFIX:
        if (_state == JSIDLE) {
            serialport->write(refixCommand, sizeof(refixCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xAA) serialport->read();
            if (serialport->available() >= 3) {
                if (serialport->read() == 0xAA && serialport->read() == 0x55 && serialport->read() == 0xAF)
                    Serial.println("Set Joystick Calibration OK.");
                else
                    Serial.println("Set Joystick Calibration : NO ACK!");
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Refix Joystick Center Position Timeout!");
            }                
        }
        break;
    case JCMD_RESET:
        if (_state == JSIDLE) {
            resetCommand[5] = (_addr == -1) ? 0 : _addr;
            serialport->write(resetCommand, sizeof(resetCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xAA) serialport->read();
            if (serialport->available() >= 3) {
                if (serialport->read() == 0xAA && serialport->read() == 0x55 && serialport->read() == 0xAF)
                    Serial.println("Reset Joystick OK.");
                else
                    Serial.println("Reset Joystick : NO ACK!");
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Reset Joystick Timeout!");
            }                
        }
        break;
    case JCMD_SEL_PRTCL:
        if (_state == JSIDLE) {
            protocolCommand[2] = 0x01; // RS232
            serialport->write(protocolCommand, sizeof(protocolCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            if (serialport->available() >= 3) {
                // 處理回傳值
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Set Joystick Protocol Timeout!");
            }                
        }
        break;
    case JCMD_REF_RATE:
        if (_state == JSIDLE) {
            refreshCommand[5] = _refreshRate; // default: 20ms
            serialport->write(refreshCommand, sizeof(refreshCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xAA) serialport->read();
            if (serialport->available() >= 3) {
                if (serialport->read() == 0xAA && serialport->read() == 0x55 && serialport->read() == 0xAF)
                    Serial.println("Set Joystick Refresh Rate OK.");
                else
                    Serial.println("Set Joystick Refresh Rate : NO ACK!");
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Set Joystick Refresh Rate Timeout!");
            }                
        }
        break;
    case JCMD_SET_MODE:
        if (_state == JSIDLE) {
            modeCommand[5] = _JMode;
            serialport->write(modeCommand, sizeof(modeCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xAA) serialport->read();
            if (serialport->available() >= 3) {
                if (serialport->read() == 0xAA && serialport->read() == 0x55 && serialport->read() == 0xAF)
                    Serial.println("Set Joystick Mode OK.");
                else
                    Serial.println("Set Joystick Mode : NO ACK!");
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Set Joystick Mode Timeout!");
            }                
        }
        break;
    case JCMD_GET_INFO:
        if (_state == JSIDLE) {
            serialport->write(infoCommand, sizeof(infoCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xFF) serialport->read();
            if (serialport->available() >= 13) {
                unsigned char chksum = 0;
                for (int i=0; i<13; i++)
                    _buf[i] = (unsigned char)serialport->read();

                for (int i=1; i<12; i++)
                    chksum += (unsigned char)_buf[i];
                
                if (chksum == _buf[12]) {
                    for (int i=0; i<13; i++) {
                        Serial.print(_buf[i], HEX);
                        Serial.print(" ");
                    }
                    Serial.println();
                }
                
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Get Joystick Info Timeout!");
            }                
        }
        break;
    case JCMD_SET_BAUD:
        if (_state == JSIDLE) {
            baudCommand[5] = _baudIdx;
            serialport->write(baudCommand, sizeof(baudCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xAA) serialport->read();
            if (serialport->available() >= 3) {
                if (serialport->read() == 0xAA && serialport->read() == 0x55 && serialport->read() == 0xAF)
                    Serial.println("Set Joystick Baudrate OK.");
                else
                    Serial.println("Set Joystick Baudrate : NO ACK!");
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Set Joystick Baudrate Timeout!");
            }
        }
        break;
    case JCMD_GET_STAT:
        if (_state == JSIDLE) {
            stateCommand[5] = _addr;
            serialport->write(stateCommand, sizeof(stateCommand));
            _state = JSRECV;
            _t = millis();
        } else if (_state == JSRECV) {
            while (serialport->available() > 0 && serialport->peek() != 0xFF) serialport->read();
            if (serialport->available() >= 10) {
                unsigned char chksum = 0;
                for (int i=0; i<10; i++)
                    _buf[i] = (unsigned char)serialport->read();

                for (int i=1; i<9; i++)
                    chksum += (unsigned char)_buf[i];
                
                if (_buf[0] == 0xFF) {
                    if (_buf[9] == chksum) {
                        _Y = (((short)_buf[2]) << 8) | _buf[3];
                        _X = (((short)_buf[4]) << 8) | _buf[5];
                        _Z = (((short)_buf[6]) << 8) | _buf[7];
                        _btnPressed = (_buf[8] == 0x20) ? true : false;
                    } else {
                        Serial.println("Check sum ERROR");
                    }
                }
                _state = JSIDLE;
            } else if ((millis() - _t) > _timeout) {
                _state = JSIDLE;
                Serial.println("Get Joystick State Timeout!");
            }                
        }
        break;
    }
    
    if (_state != JSIDLE)
        return true; // Working...

    return false;
}

bool _3DJoystick::update(JoystickCommand command) {
    bool ret;
    
    if (pre_command != NO_JCMD && pre_command != command)
        while (_si_update(pre_command)); // 等待前一個命令做完
    
    pre_command = command;
    ret = _si_update(command);
    
    if(!ret) {
        pre_command = NO_JCMD;
        return false; // Complete
    }
    
    return true; // Working...
}

bool _3DJoystick::begin(JoystickDevice dev, SerialInterface &sp, int addr, unsigned int new_baud) {

    if (dev == SMC30D1) {
        // if (new_baud == DEFAULT_BAUD) sp.begin(115200);
        // else if (new_baud > 50) sp.begin(new_baud);
        
        serialport = &sp;
        
        _Mode = J_ETHERCAT;
        _buf = (unsigned char*)malloc(64);
        
        if (addr != -1)
            _addr = addr;
        _state = JSIDLE;
        
        while (update(JCMD_SET_MODE));
        while (update(JCMD_REFIX));
        
        if (addr != -1)
            while (update(JCMD_SET_ADDR));
        
        unsigned long t = millis();
        while ((millis() - t) < 500) sp.available(); // call update() for 500ms
        while (sp.available()) sp.read(); // clear ALL recv date
    
        _begined = true;
    } else
        return false;
    
    return true;
}

bool _3DJoystick::begin(int addr) {
    if (_Mode == J_NOSETMODE) return false;
    
    if (serialport != NULL) {
        _buf = (unsigned char*)malloc(64);
        
        if (addr != -1)
            _addr = addr;
        _state = JSIDLE;
        
        while (update(JCMD_SET_MODE));
        while (update(JCMD_REFIX));
        
        if (addr != -1)
            while (update(JCMD_SET_ADDR));
        
        unsigned long t = millis();
        while ((millis() - t) < 500) serialport->available(); // call update() for 500ms
        while (serialport->available()) serialport->read(); // clear ALL recv date
    
        _begined = true;
    } else
        return false;

    return true;
}

void _3DJoystick::autoCalibration(void) {
    while (update(JCMD_REFIX));
}

void _3DJoystick::setMasterMode(void) {
    _JMode = MASTER_MODE;
    while (update(JCMD_SET_MODE));
    while (update(JCMD_RESET));
}

void _3DJoystick::setRefreshRate(unsigned char t) {
    if (t < 10 || t > 100) {
        Serial.println("refresh rate is >= 10ms and <= 100ms");
        printf("refresh rate is >= 10ms and <= 100ms");
        return;
    }
    
    _refreshRate = t;
    while (update(JCMD_REF_RATE));
}

void _3DJoystick::setBaudrate(int newBaud) {
    if (!_begined) return;
    
    int index = -1;
    int bLen = sizeof(jsbauds)/sizeof(int);
    for (int i=0; i<bLen; i++) {
        if (newBaud == jsbauds[i]) {
            index = i;
            break;
        }
    }
    if (index == -1) return;

    _baudIdx = index;
    while (update(JCMD_SET_BAUD));
    while (update(JCMD_RESET));
}

int _3DJoystick::getX(bool block) {
    if (!_begined) return 0;
    
    if (_JMode == MASTER_MODE) {
        _state = JSRECV;
        _t = millis();
    }
    
    if (block)
        while (update(JCMD_GET_STAT));
    else
        update(JCMD_GET_STAT);
    
    if (_X == -1) return 0;
    
    return _X - 0x200;
}

int _3DJoystick::getY(bool block) {
    if (!_begined) return 0;
    
    if (_JMode == MASTER_MODE) {
        _state = JSRECV;
        _t = millis();
    }
    
    if (block)
        while (update(JCMD_GET_STAT));
    else
        update(JCMD_GET_STAT);
    
    if (_Y == -1) return 0;
    
    return _Y - 0x200;
}

int _3DJoystick::getZ(bool block) {
    if (!_begined) return 0;
    
    if (_JMode == MASTER_MODE) {
        _state = JSRECV;
        _t = millis();
    }
    
    if (block)
        while (update(JCMD_GET_STAT));
    else
        update(JCMD_GET_STAT);
    
    if (_Z == -1) return 0;

    return _Z - 0x200;
}

bool _3DJoystick::btnPressed(bool block) {
    if (!_begined) return false;
    
    if (_JMode == MASTER_MODE) {
        _state = JSRECV;
        _t = millis();
    }
    
    if (block)
        while (update(JCMD_GET_STAT));
    else
        update(JCMD_GET_STAT);
    
    return _btnPressed;
}

_3DJoystick Joystick(1000);



// RFID
// 注意: RFID 的 protocol
// 送出去的封包中，len 這個參數有包含 chksum
// 讀回來的封包中，len 這個參數沒有包含 chksum
// 這是文傑設計上的不一致
#define RFID_DEBUG    (0)

ECRFID::ECRFID(int blockingLevel, unsigned long timeout) {
    myRFID.type = 0;
    myRFID.memsize = 0;
    myRFID.uid_size = 0;
    for (int i=0; i<7; i++) myRFID.uid[i] = 0;
    _timeout = timeout;
    _t = 0;
    _blockingLevel = blockingLevel;
}

static bool isRFIDCheckSumOK(unsigned char* buf, int len) {
    unsigned char chksum = len; // chksum including len, so we set it as len first.
    for (int i=0; i<len; i++)
        chksum += buf[i];
    if (chksum == buf[len]) return true;
    return false;
}

void ECRFID::_handleData() {
    // _recvBuf[0] 總是 command
    int cmd = _recvBuf[0];
    if (cmd == RCMD_SCAN_CARD) {
        myRFID.type = _recvBuf[1];
        myRFID.memsize = ((unsigned short)_recvBuf[3] << 8) | _recvBuf[2];
        myRFID.uid_size = _recvBuf[4];
        for (int i = 0; i < myRFID.uid_size; i++) myRFID.uid[i] = _recvBuf[5+i];
        _result = true;
    } else if (cmd == RCMD_READ_CARD) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = true;
            memset(_readbuf, 0, sizeof(_readbuf));
            _readLen = _recvlen-5; // 要減 5 是因為扣掉 chksum + 0xAA + 0x55 + cmd + result 共 5  個 bytes
            for (int i=0; i<_readLen; i++) 
                _readbuf[i] = _recvBuf[2+i];
        } else {
            _result = false;
            Serial.println("Error: Read Card NG.");
        }
    } else if (cmd == RCMD_SELECT_CARD) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = false; // 不要讓 available() 有反應，當作沒有收到這個回傳封包
            if (RFID_DEBUG) Serial.println("Select card OK.");
        } else {
            _result = false;
            Serial.println("Error: Select card NG.");
        }
    } else if (cmd == RCMD_WRITE_CARD) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = false; // 不要讓 available() 有反應，當作沒有收到這個回傳封包
            if (RFID_DEBUG) Serial.println("Write 4 bytes to card OK.");
        } else {
            _result = false;
            Serial.println("Error: Write 4 bytes to card NG.");
        }
    } else if (cmd == RCMD_COMPATIBILITY_WRITE) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = false; // 不要讓 available() 有反應，當作沒有收到這個回傳封包
            if (RFID_DEBUG) Serial.println("Write 16 bytes to card OK.");
        } else {
            _result = false;
            Serial.println("Error: Write 16 bytes to card NG.");
        }
    } else if (cmd == RCMD_BEEP) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = false; // 不要讓 available() 有反應，當作沒有收到這個回傳封包
            if (RFID_DEBUG) Serial.println("Set beep OK.");
        } else {
            _result = false;
            Serial.println("Error: Set beep NG.");
        }
    } else if (cmd == RCMD_RFLED) {
        if (_recvBuf[1] == 0x01) { // Success
            _result = false; // 不要讓 available() 有反應，當作沒有收到這個回傳封包
            if (RFID_DEBUG) Serial.println("Set LED OK.");
        } else {
            _result = false;
            Serial.println("Error: Set LED NG.");
        }
    }
}

bool ECRFID::_si_update() {
    
    if (_state == RSREADY1) {
        if (serialport->available() >=2) {
            if (serialport->peek() != _commandBuf[0])
                serialport->read(); // 讀掉非 0x55 的值
            else {
                serialport->read(); // 讀掉 0x55
                if (serialport->peek() != _commandBuf[1]) return false; // 重來 (不是讀掉)
                else {
                    serialport->read(); // 讀掉 0xAA
                    _state = RSRECV1;
                    _t = millis();
                }
            }
        }
    } else if (_state == RSRECV1) {
        if (serialport->available() > 0) {
            _recvlen = serialport->read();
            _recvlen += 3; // 實際要接收的長度包含尾部的 0xAA, 0x55 這 2 bytes，另，被我發現，回傳的長度值居然不包含 chksum 這 1 個 byte，所以要再加 1
            _t = millis();
            _state = RSRECV2;
        } else if ((millis() - _t) > _timeout) {
            _state = RSREADY1;
            _result = false;
            Serial.println("state RSRECV1 Timeout!");
        } 
    } else if (_state == RSRECV2) {
        if (serialport->available() >= _recvlen) {
            for (int i=0; i<_recvlen; i++) _recvBuf[i] = serialport->read(); // 先全部放進內部 buf
            if (_recvBuf[_recvlen-2] != 0xAA || _recvBuf[_recvlen-1] != 0x55) {
                _state = RSREADY1;
                _result = false;
                Serial.println("No receive the correct tail data.");
                return _result;
            }
            // 開始處理數據，_recvBuf[0] 是 command，可以跳過
            if (!isRFIDCheckSumOK(_recvBuf, _recvlen - 3)) { // 要扣掉 0xAA, 0x55 尾部這 2 個 bytes 以及 chksum 這 1 個 byte
                _state = RSREADY1;
                _result = false;
                Serial.println("Check sum error\n");
            } else {
                // Check Sum 正確後
                _handleData();
            }
            
            _state = RSREADY1;
        } else if ((millis() - _t) > _timeout) {
            _state = RSREADY1;
            _result = false;
            Serial.println("state RSRECV2 Timeout!");
        }
    }
    
    if (_state != RSREADY1)
        return true; // Working...

    return false;
}

bool ECRFID::update() {
    bool ret = false;
    
    ret = _si_update();
    
    return ret; // false: Complete
               // true: Working...
}

bool ECRFID::begin(RFIDDevice dev, SerialInterface &sp, int id) {
    
    if (dev == RC522 || dev == PN532) {
        // sp.begin(115200);
        
        serialport = &sp;
        
        _RMode = R_ETHERCAT;
        _commandBuf = (unsigned char*)malloc(256);
        _recvBuf = (unsigned char*)malloc(256);
        if (_commandBuf == NULL || _recvBuf == NULL) return false;
        
        if (id != -1)
            _id = id;
        _state = RSREADY1;
        
        unsigned long t = millis();
        while ((millis() - t) < 500) sp.available(); // call update() for 500ms
        while (sp.available()) sp.read(); // clear ALL recv date
    
        _begined = true;
    } else
        return false;
    
    return true;
}

// void ECRFID::update()
// {
//     slave->update();
// }

static unsigned char getRFIDCheckSum(unsigned char* buf, int len) {
    unsigned char chksum = 0;
    for (int i=2; i<len; i++)
        chksum += buf[i];
    return chksum;
}

// 禁止連續呼叫 scan (目前會亂掉)，最好下面接 delay()
bool ECRFID::scan() {
    if (!_begined) return false;
    // if (update()) return false; // 又呼叫相同函式，等之前的命令做完或者 timeout
    
    // 清除曾經讀過的 UID
    myRFID.type = 0;
    myRFID.memsize = 0;
    myRFID.uid_size = 0;
    for (int i = 0; i < 7; i++) myRFID.uid[i] = 0;
        
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = 4; // Length inlcuding checksum
    _commandBuf[3] = RCMD_SCAN_CARD; // Command
    _commandBuf[4] = 0x0A; // Timeout 1
    _commandBuf[5] = 0x00; // Timeout 0
    _commandBuf[6] = getRFIDCheckSum(_commandBuf, 6);
    _commandBuf[7] = 0xAA;
    _commandBuf[8] = 0x55;
    _commLen = 9;
    _result = false;
    
    serialport->write(_commandBuf, _commLen); // 命令會立馬發出

    return _result;
}

bool ECRFID::read(char address) {
    if (!_begined) return false;
    // if (update()) return false; // 又呼叫相同函式，等之前的命令做完或者 timeout
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = 3; // Length inlcuding checksum
    _commandBuf[3] = RCMD_READ_CARD; // Command
    _commandBuf[4] = address; // Address Start
    _commandBuf[5] = getRFIDCheckSum(_commandBuf, 5);
    _commandBuf[6] = 0xAA;
    _commandBuf[7] = 0x55;
    _commLen = 8;
    _result = false;
    
    serialport->write(_commandBuf, _commLen); // 命令會立馬發出

    return _result;
}

bool ECRFID::selectCard(char uidSize, char* uid) {
    if (!_begined) return false;
    if (uidSize != 4 && uidSize != 7) return false;
    // if (update()) return false; // 又呼叫相同函式，等之前的命令做完或者 timeout
    
    int i = 0;
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = uidSize + 3; // Length inlcuding checksum
    _commandBuf[3] = RCMD_SELECT_CARD; // Command
    _commandBuf[4] = uidSize;
    for (i=0; i<uidSize; i++)
        _commandBuf[5+i] = uid[i];
    _commandBuf[5+i] = getRFIDCheckSum(_commandBuf, 5+i);
    _commandBuf[6+i] = 0xAA;
    _commandBuf[7+i] = 0x55;
    _commLen = 7+i+1;
    _result = false;
    
    serialport->write(_commandBuf, _commLen); // 命令會立馬發出
    
    return _result;
}

int ECRFID::getType() {
    if (myRFID.type == 0) return -1;
    return myRFID.type;
}

int ECRFID::getMemSize() {
    if (myRFID.memsize == 0) return -1;
    return myRFID.memsize;
}

int ECRFID::getUIDSize() {
    if (myRFID.uid_size == 0) return -1;
    return myRFID.uid_size;
}

unsigned char ECRFID::getUIDByte(int index) {
    if (myRFID.uid_size == 0 || index > 3 || index < 0) return 0;
    return myRFID.uid[index];
}

bool ECRFID::write(CARDCOMMAND cmd, char address, char* userData, int userDataSize) {
    if (!_begined) return false;
    // if (update()) return false; // 又呼叫相同函式，等之前的命令做完或者 timeout
    
    int i = 0;
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = userDataSize + 4; // Length inlcuding checksum
    _commandBuf[3] = cmd;
    _commandBuf[4] = address;
    _commandBuf[5] = userDataSize;
    for (i=0; i<userDataSize; i++)
        _commandBuf[6+i] = userData[i];
    _commandBuf[6+i] = getRFIDCheckSum(_commandBuf, 6+i);
    _commandBuf[7+i] = 0xAA;
    _commandBuf[8+i] = 0x55;
    _commLen = 8+i+1;
    _result = false;
    
    serialport->write(_commandBuf, _commLen); // 命令會立馬發出
    
    return _result;
}

// Block function
bool ECRFID::write4B(char address, char* userData) {
    return write(RCMD_WRITE_CARD, address, userData, 4);
}

// Block function
bool ECRFID::write16B(char address, char* userData) {
    return write(RCMD_COMPATIBILITY_WRITE, address, userData, 16);
}

// Block function
bool ECRFID::MIFR_CA(char sector, char keyNum, char* userData) {

    return true;
}

bool ECRFID::MIFR_UCA(char* userData) {
    
    return true;
}

bool ECRFID::MIFR_21X_AUTHE(char* userData) {
    
    return true;
}

bool ECRFID::Beep(char beepT) {
    if (!_begined) return false;
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = 3; // Length inlcuding checksum
    _commandBuf[3] = RCMD_BEEP; // Command
    _commandBuf[4] = beepT; // 次數
    _commandBuf[5] = getRFIDCheckSum(_commandBuf, 5);
    _commandBuf[6] = 0xAA;
    _commandBuf[7] = 0x55;
    _commLen = 8;
    _result = false;
    
    serialport->write(_commandBuf, _commLen); // 命令會立馬發出
    
    return _result;
}

bool ECRFID::Led(char which, bool onoff) {
    if (!_begined) return false;
    
    _commandBuf[0] = 0x55;
    _commandBuf[1] = 0xAA;
    _commandBuf[2] = 4; // Length inlcuding checksum
    _commandBuf[3] = RCMD_RFLED; // Command
    _commandBuf[4] = which; // red:1  green=0
    _commandBuf[5] = onoff;
    _commandBuf[6] = getRFIDCheckSum(_commandBuf, 6);
    _commandBuf[7] = 0xAA;
    _commandBuf[8] = 0x55;
    _commLen = 9;
    _result = false;
    
    serialport->write(_commandBuf, _commLen); // 命令會立馬發出
    
    return _result;
}

void ECRFID::_printResult() {
    int c;
    c = serialport->available();
    if (c > 0) {
      for (;c > 0; c--) fprintf(stderr, "%x ", serialport->read());
    }
}

int ECRFID::_available() {
    return serialport->available();
}

// 目前 available() 用於 RCMD_SCAN_CARD 和 RCMD_READ_CARD 這種需要讀取回傳值的命令用，一個命令配一個 available()，不能兩個以上命令配一個 available()
bool ECRFID::available() {
    int i, c, rlen;
    unsigned long t = 0;
    if (!_begined) return false;
    
    if (_blockingLevel == 2) {
        t = millis();
        do {
            while (update()); // 只處理一個完整封包
            if (_result) break; // 看到 _result 變 true，直接跳出
            if ((millis() - t) > _timeout) {
                Serial.println("RFID available timeout.");
                break;
            }
        } while (_available()); // 假如還有資料，繼續處理所有完整的封包 (外面loop最 lag，適合用 delay)
    } else if (_blockingLevel == 1) {
        while (update()); // 只處理一個完整封包 (外面loop次即時，適合用 millis())
    } else if (_blockingLevel == 0) {
        update(); // 分段處理封包 (外面loop最即時，適合放在多工內)
    }
    
    if (_result) {
        _result = false; // 做完事情了，清除結果
        return true; // user 看到 true 需做該做的事
    }
    
    return false;
}

// Note: you should call pushResultToBuf() after available() return true
int ECRFID::readData(char* data, unsigned int len) {
    int i;
    
    // READ command, len is 16
    for (i=0; i<len; i++) data[i] = _readbuf[i];

    return len;
}

int ECRFID::getDataLen() {
    return _readLen;
}


#define VS_ANGLE_MODE        (0)
#define VS_MOTOR_UNIT_MODE   (1)

#define DEBUG    (0)

MyVirtualServo::MyVirtualServo()
{
    servoType = UNKNOWN_VIRTUALSERVO_TYPE;
    servoDevice = NULL;
    _enable = _attached = false;
    _MaxAcc = _MaxDecAcc = _MaxVelocity = 0.0;
    _defaultHomeMode = -1;
    _homeAcc = _homeVelocity = 0.0;
    // _motorUnit = 0;
    _offset = 0;
    _ppr = 0.0;
    _acc = _decAcc = _velocity = 0.0;
    _motionProfileType = -1;
    _flag1 = CIA402_PP_ABSOLUTE;
    _flag2 = VS_ANGLE_MODE;
}

void MyVirtualServo::init(VirtualServoDeviceTypes type)
{
    servoType = type;
}

int MyVirtualServo::attach(void* slave) {
    int rc;
    
    if (slave == NULL) return -1;
    
    servoDevice = slave;
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        _defaultHomeMode = ((EthercatDevice_CiA402*)servoDevice)->driveGetHomingMethod();
        _homeVelocity = ((EthercatDevice_CiA402*)servoDevice)->driveGetHomingSpeedDuringSearchForSwitch();
        _homeAcc = ((EthercatDevice_CiA402*)servoDevice)->driveGetHomingAcceleration();
        // rc = ((EthercatDevice_CiA402*)servoDevice)->driveSetMaxProfileVelocity(200.0);
        // if (rc < 0) printf("1Error: %d\n", rc);
        //_MaxVelocity = ((EthercatDevice_CiA402*)servoDevice)->driveGetMaxMotorSpeed();
        // printf("MaxVelocity: %f\n", _MaxVelocity);
        // rc = ((EthercatDevice_CiA402*)servoDevice)->driveSetMaxAcceleration(200.0);
        // if (rc < 0) printf("2Error: %d\n", rc);
        //_MaxAcc = ((EthercatDevice_CiA402*)servoDevice)->driveGetMaxAcceleration();
        // printf("MaxAcc: %f\n", _MaxAcc);
        // rc = ((EthercatDevice_CiA402*)servoDevice)->driveSetMaxDeceleration(200.0);
        // if (rc < 0) printf("3Error: %d\n", rc);
        //_MaxDecAcc = ((EthercatDevice_CiA402*)servoDevice)->driveGetMaxDeceleration();
        // printf("MaxDec: %f\n", _MaxDecAcc);

        _ppr = ((EthercatDevice_CiA402*)servoDevice)->driveGetMotorResolution(); // T120/T600/Panasonic will get 0
        if (DEBUG) printf("ppr getting from machine: %f\n", _ppr);
        angleMap(0.0, 360.0, 0.0, _ppr);
        
        _acc = _decAcc = _MaxAcc;
        _velocity = _MaxVelocity;
        
        _motionProfileType = 0; // T Acc/Dec
        _enable = (((EthercatDevice_CiA402*)servoDevice)->driveGetState() == CIA402_OPERATION_ENABLED) ? true : false;
        
        ((EthercatDevice_CiA402*)servoDevice)->setCiA402Mode(CIA402_PP_MODE);
        ((EthercatDevice_CiA402*)servoDevice)->setSoftwarePositionLimit(0x80000000L, 0x7FFFFFFFL);

        ((EthercatDevice_CiA402*)servoDevice)->pp_SetMotionProfileType(_motionProfileType);
    }
    
    _attached = true;
    
    return 0;
}

int MyVirtualServo::attached(void) {
    if (servoDevice == NULL) return -1;
    
    if (DEBUG) printf("ppr: %f maxAcc: %f maxDecAcc: %f maxVelocity: %f defaultHomeMode: %d, homeAcc: %f homeVelocity: %f\n", _ppr, _MaxAcc, _MaxDecAcc, _MaxVelocity, _defaultHomeMode, _homeAcc, _homeVelocity);
    //while(1);

    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetHomingMethod());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetHomingSpeedDuringSearchForSwitch());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetHomingAcceleration());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetMaxMotorSpeed());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetMaxAcceleration());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetMaxDeceleration());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetProfileVelocity());
    // printf("%f\n", ((EthercatDevice_CiA402*)servoDevice)->driveGetProfileAcceleration());

    return _attached;
}

int MyVirtualServo::setVelocity(double velocity) {
    
    if (servoDevice == NULL) return -1;
    
    // if (_MaxVelocity > 0 && _velocity > _MaxVelocity) _velocity = _MaxVelocity;
    
    _velocity = velocity;
    
    return 0;
}

int MyVirtualServo::setAcceleration(double acc) {
    
    if (servoDevice == NULL) return -1;
    
    // if (_MaxAcc > 0 && _acc > _MaxAcc) _acc = _MaxAcc;
    
    _acc = acc;
    _decAcc = acc;
    
    return 0;
}

int MyVirtualServo::setPositionType(VirtualServoPositionTypes type) {
    
    if (servoDevice == NULL) return -1;
    
    switch (type) {
    case VIRTUALSERVO_ABSOLUTE_POSITION_ANGLE:
        _flag1 = CIA402_PP_ABSOLUTE;
        _flag2 = VS_ANGLE_MODE;
        break;
    case VIRTUALSERVO_ABSOLUTE_POSITION_STEP:
        _flag1 = CIA402_PP_ABSOLUTE;
        _flag2 = VS_MOTOR_UNIT_MODE;
        break;
    case VIRTUALSERVO_RELATIVE_POSITION_ANGLE:
        _flag1 = CIA402_PP_RELATIVE;
        _flag2 = VS_ANGLE_MODE;
        break;
    case VIRTUALSERVO_RELATIVE_POSITION_STEP:
        _flag1 = CIA402_PP_RELATIVE;
        _flag2 = VS_MOTOR_UNIT_MODE;
        break;
    }
    
    _positionType = type;
    
    return 0;
}

int32_t MyVirtualServo::_angleToMotrUnit(double angle) {
       
    if (_flag1 == CIA402_PP_ABSOLUTE) {
        double x, in_min, in_max, out_min, out_max;
        
        x = angle;
        in_min = _angle1;
        in_max = _angle2;
        out_min = _motorStep1;
        out_max = _motorStep2;
        
        return ((x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min);   
    
    } else if (_flag1 == CIA402_PP_RELATIVE) {
    
        if (_ppr == 0.0) {
            if (DEBUG) printf("_ppr is zero\n");
            return 0;
        }
    
        return round(angle / _ppr);
    }
    
    return -1;
}

double MyVirtualServo::_motrUnitToAngle(int32_t position) {
    
    if (_flag1 == CIA402_PP_ABSOLUTE) {
        double x, in_min, in_max, out_min, out_max;
        
        x = position;
        in_min = _motorStep1;
        in_max = _motorStep2;
        out_min = _angle1;
        out_max = _angle2;
        
        return ((x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min);   
    
    } else if (_flag1 == CIA402_PP_RELATIVE) {
    
        // if (_ppr == 0.0) {
            // if (DEBUG) printf("_ppr is zero\n");
            // return 0;
        // }
    
        // return (double)position * _ppr;
        return 0;
    }
    
    return -1;
}

/*
double MyVirtualServo::_calVelocity(int32_t distance, double acc, double duration) {
    
    double _a = 1.0/acc;
    double _b = duration; // b
    double _c = 4.0 * (1.0/acc) * distance; // 4ac
    double _v = 0.0;
    // double _vmax = _MaxVelocity;
    
    // _v = 2 * distance / duration;
    
    // if (_v > _vmax) {
    if (_b*_b > _c) { // b^2 > 4ac
        _v = (_b - sqrt(_b*_b - _c)) / (2*_a);
        if (_v < 0.0)
            _v = (_b + sqrt(_b*_b - _c)) / (2*_a);
    } else if (_b*_b == _c) {
        _v = _b/(2*_a);
    } else // no solution
        _v = _MaxVelocity;
    // }

    return _v;
}
*/

// duration 單位是 ms
int MyVirtualServo::write(double angle) {
    
    int32_t _position;
    int rc = 0;
    
    if (servoDevice == NULL) return -1;
    
    _position = (_flag2 == VS_ANGLE_MODE) ? _angleToMotrUnit(angle + _offset) : angle + _offset;
    
    /*
    if (duration > 0) {
        if (_flag1 == CIA402_PP_ABSOLUTE)
            _velocity = _calVelocity(abs(_position - read() + _offset), _acc, duration/1000.0);
        else if (_flag1 == CIA402_PP_RELATIVE)
            _velocity = _calVelocity(abs(_position + _offset), _acc, duration/1000.0);
    }
    */
    
    if (DEBUG) printf("_ppr: %f _velocity: %f\n", _ppr, _velocity);
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        ((EthercatDevice_CiA402*)servoDevice)->setCiA402Mode(CIA402_PP_MODE); // call setCiA402Mode() here for NPM Motor
        ((EthercatDevice_CiA402*)servoDevice)->setSoftwarePositionLimit(0x80000000L, 0x7FFFFFFFL); // call setSoftwarePositionLimit() here for NPM Motor
        ((EthercatDevice_CiA402*)servoDevice)->pp_SetMotionProfileType(_motionProfileType); // call pp_SetMotionProfileType() here for NPM Motor
        
        if (!_enable) { ((EthercatDevice_CiA402*)servoDevice)->enable(); _enable = true; }
        
        if (DEBUG) printf("_position: %d acc: %f dec: %f vel: %f\n", _position, _acc, _decAcc, _velocity);
        
        ((EthercatDevice_CiA402*)servoDevice)->pp_SetAcceleration(_acc);
        ((EthercatDevice_CiA402*)servoDevice)->pp_SetDeceleration(_decAcc);
        ((EthercatDevice_CiA402*)servoDevice)->pp_SetVelocity(_velocity);
        
        ((EthercatDevice_CiA402*)servoDevice)->pp_Run(_position, _flag1, true);
    }
    
    return rc;
}

double MyVirtualServo::read() {
    
    if (servoDevice == NULL) return -1;
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        if (_flag2 == VS_ANGLE_MODE)
            return _motrUnitToAngle(((EthercatDevice_CiA402*)servoDevice)->getPositionActualValue()) - _offset;
        else
            return ((EthercatDevice_CiA402*)servoDevice)->getPositionActualValue() - _offset;
    }
    
    if (DEBUG) {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
    }
    
    return -1;
}

int MyVirtualServo::setOffset(double offset) {
    
    if (servoDevice == NULL) return -1;
    
    // It would be "Angle" or "Step" nuit
    _offset = offset;
    
    return 0;
}

/*
int MyVirtualServo::setMotorUnitPerRevolution(double ppr) {
    
    if (servoDevice == NULL) return -1;
    
    if (DEBUG) printf("ppr: %f\n", ppr);
    
    _ppr = 360.0 / ppr;
    
    return 0;
}
*/

int MyVirtualServo::pause(void) { // blocking function
    
    if (servoDevice == NULL) return -1;

    if (servoType == VIRTUALSERVO_ETHERCAT) {
        return ((EthercatDevice_CiA402*)servoDevice)->pp_Halt(10000);
    }
    
    if (DEBUG) {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
    }
    
    return -1;
}

int MyVirtualServo::resume(void) {
    
    if (servoDevice == NULL) return -1;
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        return ((EthercatDevice_CiA402*)servoDevice)->pp_Resume();
    }
    
    if (DEBUG) {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
    }
    
    return -1;
}

int MyVirtualServo::stop(void) {
    
    if (servoDevice == NULL) return -1;
    
    if (isMoving())
        pause();
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        if (_flag1 == CIA402_PP_ABSOLUTE)
            return ((EthercatDevice_CiA402*)servoDevice)->pp_Run(read(), CIA402_PP_ABSOLUTE, true);
        else if (_flag1 == CIA402_PP_RELATIVE)
            return ((EthercatDevice_CiA402*)servoDevice)->pp_Run(0, CIA402_PP_RELATIVE, true);
    }
    
    if (DEBUG) {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
    }
    
    return -1;
}

int MyVirtualServo::release(void) {
    
    if (servoDevice == NULL) return -1;
    
    _enable = false;
    stop();
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        return ((EthercatDevice_CiA402*)servoDevice)->disable();
    }
    
    if (DEBUG) {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
    }
    
    return -1;
}
    
bool MyVirtualServo::isMoving(void) {
    
    if (servoDevice == NULL) return false;
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        return !((EthercatDevice_CiA402*)servoDevice)->pp_IsTargetReached();
    }
    
    if (DEBUG) {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
    }
    
    return false;
}

int MyVirtualServo::home(void) {
    
    if (servoDevice == NULL) return 0;
    
    if (servoType == VIRTUALSERVO_ETHERCAT) {
        
        if (!_enable) { ((EthercatDevice_CiA402*)servoDevice)->enable(); _enable = true; }
        
        ((EthercatDevice_CiA402*)servoDevice)->setCiA402Mode(CIA402_HOMING_MODE);
        delay(100);
        
        ((EthercatDevice_CiA402*)servoDevice)->hm_SetHomeOffset(0);
        ((EthercatDevice_CiA402*)servoDevice)->hm_SetHomingMethod(_defaultHomeMode);
        ((EthercatDevice_CiA402*)servoDevice)->hm_SetHomingSpeeds(_homeVelocity, 20);
        ((EthercatDevice_CiA402*)servoDevice)->hm_SetHomingAcceleration(_homeAcc);
        ((EthercatDevice_CiA402*)servoDevice)->hm_Run();
        
        // #define CIA402_HM_RUNNING   (0)
        // #define CIA402_HM_ATTAINED  (1)
        // #define CIA402_HM_ERROR     (2)
        while (((EthercatDevice_CiA402*)servoDevice)->hm_IsAttained() == CIA402_HM_RUNNING);
        
        ((EthercatDevice_CiA402*)servoDevice)->setCiA402Mode(CIA402_PP_MODE);
        delay(100);
    } else {
        Serial.println("Error: No Set Servo Type");
        printf("Error: No Set Servo Type\n");
        return -1;
    }

    return 0;
}

void MyVirtualServo::angleMap(double angle1, double angle2, double motorStep1, double motorStep2) {
    
    if (servoDevice == NULL) return;
    
    _angle1 = angle1;
    _angle2 = angle2;
    _motorStep1 = motorStep1;
    _motorStep2 = motorStep2;
    if ((motorStep2 > 0.0 || motorStep1 > 0.0) && (motorStep2 - motorStep1) > 0.0) {
        _ppr = (angle2 - angle1) / (motorStep2 - motorStep1);
    }
}

void* MyVirtualServo::getServoDevice(void) {
	return servoDevice;
}

double MyVirtualServo::getT600Voltage(void) {
    
    if (servoDevice == NULL) return 0.0;
    
    return (((EthercatDevice_CiA402*)servoDevice)->sdoUpload16(0x5003, 0, 100000))/100.0; // psVoltage
}

double MyVirtualServo::getT600Temperature(void) {
    
    if (servoDevice == NULL) return 0.0;
    
    return (((EthercatDevice_CiA402*)servoDevice)->sdoUpload16(0x5001, 2, 100000))/100.0; // motorTemperature
}

double MyVirtualServo::getT600ServoCurrent(void) {
    
    if (servoDevice == NULL) return 0.0;
    
    return (((EthercatDevice_CiA402*)servoDevice)->sdoUpload16(0x5004, 0, 100000))/100.0; // servoCurrent
}


#define MAX_FRAMES      (256)
#define MAX_FRAME_SIZE  (1536)

struct NetworkFrame_t
{
    list_head node;
    size_t size;
    uint8_t data[MAX_FRAME_SIZE];
};

struct NetworkTransceiver_t
{
    NetworkFrame_t pool[MAX_FRAMES];
    NetworkFrame_t *frame;
    list_head free;
    list_head head;
    struct pt pt;
};

struct NetworkEoE_t
{
    NetworkTransceiver_t tx;
    NetworkTransceiver_t rx;
    uint32_t inProgress:1;
};

NetworkEoE::NetworkEoE(EthercatDevice &device, uint8_t port)
{
    this->_privateData = NULL;
    this->_device = &device;
    this->_master = NULL;
    this->_slaveNo = 0;
    this->_port = port;
}

NetworkEoE::NetworkEoE(EthercatMaster &master, uint16_t slave_no, uint8_t port)
{
    this->_privateData = NULL;
    this->_device = NULL;
    this->_master = &master;
    this->_slaveNo = slave_no;
    this->_port = port;
}

NetworkEoE::~NetworkEoE()
{
    end();
}

int NetworkEoE::begin()
{
    NetworkEoE_t *network;

    if (this->_privateData)
        return  0;
    if (io_Init() == false)
        return -1;
    if ((network = (NetworkEoE_t *)malloc(sizeof(NetworkEoE_t))) == NULL) {
        io_Close();
        return -1;
    }
    memset(network, 0, sizeof(NetworkEoE_t));
    PT_INIT(&network->tx.pt);
    PT_INIT(&network->rx.pt);
    INIT_LIST_HEAD(&network->tx.free);
    INIT_LIST_HEAD(&network->tx.head);
    INIT_LIST_HEAD(&network->rx.free);
    INIT_LIST_HEAD(&network->rx.head);
    for (int i = 0; i < MAX_FRAMES; i++) {
        INIT_LIST_HEAD(&network->tx.pool[i].node);
        list_add_tail(&network->tx.pool[i].node, &network->tx.free);
    }
    for (int i = 0; i < MAX_FRAMES; i++) {
        INIT_LIST_HEAD(&network->rx.pool[i].node);
        list_add_tail(&network->rx.pool[i].node, &network->rx.free);
    }
    this->_privateData = network;

    return 0;
}

void NetworkEoE::end()
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;

    if (network == NULL)
        return;

    if (this->_device) {
        this->_device->eoeRead_End();
        this->_device->eoeWrite_End();
    } else {
        this->_master->eoeRead_End(this->_slaveNo);
        this->_master->eoeWrite_End(this->_slaveNo);
    }
    this->_privateData = NULL;
    free(network);
    io_Close();
}

NetIfaceType NetworkEoE::getType() const
{
    return NIF_TYPE_EOE;
}

int NetworkEoE::processRxFrame()
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;
    int status;

    PT_BEGIN(&network->rx.pt);
    PT_WAIT_UNTIL(&network->rx.pt, !list_empty(&network->rx.free));
    network->rx.frame = list_first_entry(&network->rx.free, NetworkFrame_t, node);
    network->rx.frame->size = 0;
    if (this->_device) {
        PT_WAIT_UNTIL(&network->rx.pt, this->_device->eoeRead_Begin(this->_port, network->rx.frame->data) >= 0);
        PT_WAIT_UNTIL(&network->rx.pt, (status = this->_device->eoeRead_Status()) != ECAT_EOE_STATUS_BUSY);
        if (status == ECAT_EOE_STATUS_SUCCESS)
            network->rx.frame->size = this->_device->eoeRead_ReadLength();
        this->_device->eoeRead_End();
    } else {
        PT_WAIT_UNTIL(&network->rx.pt, this->_master->eoeRead_Begin(this->_slaveNo, this->_port, network->rx.frame->data) >= 0);
        PT_WAIT_UNTIL(&network->rx.pt, (status = this->_master->eoeRead_Status(this->_slaveNo)) != ECAT_EOE_STATUS_BUSY);
        if (status == ECAT_EOE_STATUS_SUCCESS)
            network->rx.frame->size = this->_master->eoeRead_ReadLength(this->_slaveNo);
        this->_master->eoeRead_End(this->_slaveNo);
    }
    if (this->_promiscuous == false && network->rx.frame->size > sizeof(this->_macAddress) &&
       (network->rx.frame->data[0] != 0xFF || network->rx.frame->data[1] != 0xFF ||
        network->rx.frame->data[2] != 0xFF || network->rx.frame->data[3] != 0xFF ||
        network->rx.frame->data[4] != 0xFF || network->rx.frame->data[5] != 0xFF) &&
       (network->rx.frame->data[0] != this->_macAddress[0] || network->rx.frame->data[1] != this->_macAddress[1] ||
        network->rx.frame->data[2] != this->_macAddress[2] || network->rx.frame->data[3] != this->_macAddress[3] ||
        network->rx.frame->data[4] != this->_macAddress[4] || network->rx.frame->data[5] != this->_macAddress[5]))
        network->rx.frame->size = 0;
    if (network->rx.frame->size > 0) {
        list_move_tail(&network->rx.frame->node, &network->rx.head);
        if (this->_receivedCallback)
            this->_receivedCallback(this->_receivedData);
    }
    PT_END(&network->rx.pt);
}

int NetworkEoE::processTxFrame()
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;

    PT_BEGIN(&network->tx.pt);
    PT_WAIT_UNTIL(&network->tx.pt, !list_empty(&network->tx.head));
    network->tx.frame = list_first_entry(&network->tx.head, NetworkFrame_t, node);
    if (this->_device) {
        PT_WAIT_UNTIL(&network->tx.pt, this->_device->eoeWrite_Begin(this->_port, network->tx.frame->data, network->tx.frame->size) >= 0);
        PT_WAIT_UNTIL(&network->tx.pt, this->_device->eoeWrite_Status() != ECAT_EOE_STATUS_BUSY);
        this->_device->eoeWrite_End();
    } else {
        PT_WAIT_UNTIL(&network->tx.pt, this->_master->eoeWrite_Begin(this->_slaveNo, this->_port, network->tx.frame->data, network->tx.frame->size) >= 0);
        PT_WAIT_UNTIL(&network->tx.pt, this->_master->eoeWrite_Status(this->_slaveNo) != ECAT_EOE_STATUS_BUSY);
        this->_master->eoeWrite_End(this->_slaveNo);
    }
    list_move_tail(&network->tx.frame->node, &network->tx.free);
    if (this->_sendCompletedCallback)
        this->_sendCompletedCallback(this->_sendCompletedData, 0);
    PT_END(&network->tx.pt);
}

void NetworkEoE::process()
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;

    if (network == NULL)
        return;
    if (network->inProgress)
        return;

    network->inProgress = 1;
    if (this->_device == NULL) {
        this->_master->update();
    } else
    if (this->_device->getMaster()) {
        this->_device->getMaster()->update();
    }
    processRxFrame();
    processTxFrame();
    network->inProgress = 0;
}

EthernetFrame NetworkEoE::requestFrame()
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;
    NetworkFrame_t *netframe = NULL;

    if (network == NULL)
        return NULL;

    io_DisableINT();
    if (list_empty(&network->tx.free) == 0)
    {
        netframe = list_first_entry(&network->tx.free, NetworkFrame_t, node);
        list_del(&netframe->node);
    }
    io_RestoreINT();

    return (netframe == NULL) ? (NULL) : (&netframe->data);
}

void NetworkEoE::sendFrame(EthernetFrame frame, size_t size)
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;
    NetworkFrame_t *netframe;

    if (network == NULL)
        return;
    if (frame == NULL)
        return;

    netframe = container_of(frame, NetworkFrame_t, data);
    netframe->size = size;

    io_DisableINT();
    list_add_tail(&netframe->node, &network->tx.head);
    io_RestoreINT();
}

EthernetFrame NetworkEoE::receiveFrame(size_t *psize)
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;
    NetworkFrame_t *netframe = NULL;

    if (network == NULL)
        return NULL;

    io_DisableINT();
    if (list_empty(&network->rx.head) == 0)
    {
        netframe = list_first_entry(&network->rx.head, NetworkFrame_t, node);
        psize[0] = netframe->size;
        list_del(&netframe->node);
    }
    io_RestoreINT();

    return (netframe == NULL) ? (NULL) : (&netframe->data);
}

void NetworkEoE::releaseFrame(EthernetFrame frame)
{
    NetworkEoE_t *network = (NetworkEoE_t *)this->_privateData;
    NetworkFrame_t *netframe;

    if (network == NULL)
        return;
    if (frame == NULL)
        return;

    netframe = container_of(frame, NetworkFrame_t, data);

    io_DisableINT();
    list_add_tail(&netframe->node, &network->rx.free);
    io_RestoreINT();
}


struct NetworkSerial_t
{
    NetworkTransceiver_t tx;
    NetworkTransceiver_t rx;
    uint8_t rxRawData[2000];
    uint8_t txRawData[2000];
    uint8_t helper[2000];
    struct pt pt;
    timer_t tm;

    NetworkFrame_t *txFrame;
    void *txData;
    size_t txDataSize;
    size_t txDataPointer;

    uint32_t inProgress:1,
             isReceiving:1;
};

static uint16_t EcProtocolCRC16(void *pData, size_t size, void *helper)
{
    uint16_t result;

    /*
        Width:  16
        Poly:   0x8005
                X^16 + X^15 + X^2 + 1   => 11000000000000101
                                        =>  1000000000000101 => 0x8005
        INIT:   0xFFFF
        XOROUT: 0x0000
        REFIN:  true
        REFOUT: true
    */
    crc_calc(16, 0x8005, 0xFFFF, 0x0000, true, true, (uint8_t *)pData, size, &result, (uint8_t *)helper);

    return result;
}

NetworkSerial::NetworkSerial(SerialInterface &iface)
{
    this->_iface = &iface;
    this->_privateData = NULL;
}

NetworkSerial::~NetworkSerial()
{
    end();
}

int NetworkSerial::begin()
{
    NetworkSerial_t *network;

    if (this->_privateData)
        return  0;
    if (io_Init() == false)
        return -1;
    if ((network = (NetworkSerial_t *)malloc(sizeof(NetworkSerial_t))) == NULL) {
        io_Close();
        return -1;
    }
    memset(network, 0, sizeof(NetworkSerial_t));
    PT_INIT(&network->pt);
    PT_INIT(&network->tx.pt);
    PT_INIT(&network->rx.pt);
    INIT_LIST_HEAD(&network->tx.free);
    INIT_LIST_HEAD(&network->tx.head);
    INIT_LIST_HEAD(&network->rx.free);
    INIT_LIST_HEAD(&network->rx.head);
    for (int i = 0; i < MAX_FRAMES; i++) {
        INIT_LIST_HEAD(&network->tx.pool[i].node);
        list_add_tail(&network->tx.pool[i].node, &network->tx.free);
    }
    for (int i = 0; i < MAX_FRAMES; i++) {
        INIT_LIST_HEAD(&network->rx.pool[i].node);
        list_add_tail(&network->rx.pool[i].node, &network->rx.free);
    }
    this->_privateData = network;

    return 0;
}

void NetworkSerial::end()
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;

    if (network == NULL)
        return;

    this->_privateData = NULL;
    free(network);
    io_Close();
}

NetIfaceType NetworkSerial::getType() const
{
    return NIF_TYPE_VIRTUAL;
}

static inline int ifaceRead(SerialInterface *iface, void *buffer, int length)
{
    if (iface->available() < length)
        return 0;
    for (int i = 0; i < length; i++)
        ((uint8_t *)buffer)[i] = iface->read();
    return length;
}

static inline int ifaceWrite(NetworkSerial_t *network, void *data, size_t size)
{
    if (network->txDataPointer < network->txDataSize)
        return 0;

    network->txData = data;
    network->txDataSize = size;
    network->txDataPointer = 0;

    return 1;
}

static inline int ifaceTryGetWriteResult(NetworkSerial_t *network, SerialInterface *iface)
{
    if (network->txDataPointer < network->txDataSize) {
        int rc = iface->write(&((const uint8_t *)network->txData)[network->txDataPointer], network->txDataSize - network->txDataPointer);
        if (rc > 0)
            network->txDataPointer += rc;
    }

    return !!(network->txDataPointer >= network->txDataSize);
}

static inline int processReceivePacket(NetworkSerial_t *network, EcProtocolPacket *packet, SerialInterface *iface)
{
    if (network->isReceiving && timer_expired(&network->tm)) {
        network->isReceiving = 0;
        PT_INIT(&network->pt);
    }

    PT_BEGIN(&network->pt);
    do {
        do {
            network->isReceiving = 0;
            do {
                PT_WAIT_UNTIL(&network->pt, ifaceRead(iface, &packet->Markder, EC_FRAME_MARKER_SIZE) > 0);
            } while (packet->Markder != EC_START_FLAG);
            network->isReceiving = 1;
            timer_start(&network->tm, EC_RX_TIMEOUT_MS * 1000);
            PT_WAIT_UNTIL(&network->pt, ifaceRead(iface, &packet->Type, EC_TYPE_SIZE) > 0);
            PT_WAIT_UNTIL(&network->pt, ifaceRead(iface, &packet->Length, EC_LENGTH_SIZE) > 0);
        } while ((size_t)packet->Length + EC_TRANSPORT_OVERHEAD > sizeof(network->helper));
        PT_WAIT_UNTIL(&network->pt, ifaceRead(iface, packet->Payload, EC_CRC_SIZE + packet->Length) > 0);
    } while (EcProtocolCRC16(&packet->Type, EC_CRC_PTD_HDR_SIZE + packet->Length, network->helper) != *(uint16_t *)&packet->Payload[packet->Length]);
    network->isReceiving = 0;
    PT_END(&network->pt);
}

int NetworkSerial::processRxFrame()
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;
    EcProtocolPacket *packet = (EcProtocolPacket *)network->rxRawData;
    NetworkFrame_t *frame;

    PT_BEGIN(&network->rx.pt);
    PT_WAIT_UNTIL(&network->rx.pt, !list_empty(&network->rx.free));
    PT_WAIT_UNTIL(&network->rx.pt, processReceivePacket(network, packet, this->_iface));
    if (packet->Type == EC_TYPE_FRAGMENT && packet->Length > sizeof(EcEoeFragment) + sizeof(this->_macAddress)) {
        frame = list_first_entry(&network->rx.free, NetworkFrame_t, node);
        frame->size = packet->Length - sizeof(EcEoeFragment);
        if (this->_promiscuous == false &&
           (packet->EoE.Payload[0] != 0xFF || packet->EoE.Payload[1] != 0xFF ||
            packet->EoE.Payload[2] != 0xFF || packet->EoE.Payload[3] != 0xFF ||
            packet->EoE.Payload[4] != 0xFF || packet->EoE.Payload[5] != 0xFF) &&
           (packet->EoE.Payload[0] != this->_macAddress[0] || packet->EoE.Payload[1] != this->_macAddress[1] ||
            packet->EoE.Payload[2] != this->_macAddress[2] || packet->EoE.Payload[3] != this->_macAddress[3] ||
            packet->EoE.Payload[4] != this->_macAddress[4] || packet->EoE.Payload[5] != this->_macAddress[5]))
            frame->size = 0;
        if (frame->size > 0) {
            memcpy(frame->data, packet->EoE.Payload, frame->size);
            if (frame->size < 60) {
                memset(&frame->data[frame->size], 0, 60 - frame->size);
                frame->size = 60;
            }
            list_move_tail(&frame->node, &network->rx.head);
            if (this->_receivedCallback)
                this->_receivedCallback(this->_receivedData);
        }
    }
    PT_END(&network->rx.pt);
}

int NetworkSerial::processTxFrame()
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;
    EcProtocolPacket *packet = (EcProtocolPacket *)network->txRawData;

    PT_BEGIN(&network->tx.pt);
    PT_WAIT_UNTIL(&network->tx.pt, !list_empty(&network->tx.head));
    network->txFrame = list_first_entry(&network->tx.head, NetworkFrame_t, node);
    packet->Markder = EC_START_FLAG;
    packet->Type = EC_TYPE_FRAGMENT;
    packet->Length = EC_EOE_ADDR_SIZE + network->txFrame->size;
    packet->EoE.DeviceID = EC_BROADCAST_ID;
    packet->EoE.Port = EC_BROADCAST_PORT;
    memcpy(packet->EoE.Payload, network->txFrame->data, network->txFrame->size);
    *(uint16_t *)&packet->Payload[packet->Length] = EcProtocolCRC16(&packet->Type, EC_CRC_PTD_HDR_SIZE + packet->Length, network->helper);
    PT_WAIT_UNTIL(&network->tx.pt, ifaceWrite(network, &network->txRawData, EC_TRANSPORT_OVERHEAD + packet->Length) > 0);
    PT_WAIT_UNTIL(&network->tx.pt, ifaceTryGetWriteResult(network, this->_iface) > 0);
    list_move_tail(&network->txFrame->node, &network->tx.free);
    if (this->_sendCompletedCallback)
        this->_sendCompletedCallback(this->_sendCompletedData, 0);
    PT_END(&network->tx.pt);
}

void NetworkSerial::process()
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;

    if (network == NULL)
        return;
    if (network->inProgress)
        return;

    network->inProgress = 1;
    processRxFrame();
    processTxFrame();
    network->inProgress = 0;
}

EthernetFrame NetworkSerial::requestFrame()
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;
    NetworkFrame_t *netframe = NULL;

    if (network == NULL)
        return NULL;

    io_DisableINT();
    if (list_empty(&network->tx.free) == 0)
    {
        netframe = list_first_entry(&network->tx.free, NetworkFrame_t, node);
        list_del(&netframe->node);
    }
    io_RestoreINT();

    return (netframe == NULL) ? (NULL) : (&netframe->data);
}

void NetworkSerial::sendFrame(EthernetFrame frame, size_t size)
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;
    NetworkFrame_t *netframe;

    if (network == NULL)
        return;
    if (frame == NULL)
        return;

    netframe = container_of(frame, NetworkFrame_t, data);
    netframe->size = size;

    io_DisableINT();
    list_add_tail(&netframe->node, &network->tx.head);
    io_RestoreINT();
}

EthernetFrame NetworkSerial::receiveFrame(size_t *psize)
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;
    NetworkFrame_t *netframe = NULL;

    if (network == NULL)
        return NULL;

    io_DisableINT();
    if (list_empty(&network->rx.head) == 0)
    {
        netframe = list_first_entry(&network->rx.head, NetworkFrame_t, node);
        psize[0] = netframe->size;
        list_del(&netframe->node);
    }
    io_RestoreINT();

    return (netframe == NULL) ? (NULL) : (&netframe->data);
}

void NetworkSerial::releaseFrame(EthernetFrame frame)
{
    NetworkSerial_t *network = (NetworkSerial_t *)this->_privateData;
    NetworkFrame_t *netframe;

    if (network == NULL)
        return;
    if (frame == NULL)
        return;

    netframe = container_of(frame, NetworkFrame_t, data);

    io_DisableINT();
    list_add_tail(&netframe->node, &network->rx.free);
    io_RestoreINT();
}

