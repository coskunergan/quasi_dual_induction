class quasi_driver
{
private:
    ADC_t Adc_Index;
    uint16_t RmsCalcTimer;
    uint32_t RmsCurrentSum;
    uint32_t RmsVacSum;
    uint32_t RmsVceSum;
    uint32_t RmsNtcPlateSum;
    uint32_t RmsNtcCoolerSum;
    uint16_t RmsPower;
    uint16_t RmsCurrent;
    uint16_t RmsVac;
    uint16_t RmsVce;
    uint16_t RmsNtcCooler;
    uint16_t RmsNtcPlate;
    long PI_Interger_Update(PI_Controller *pi, long setpoint, long measurement);	
	
public:
	uint16_t *pulseperiod;
    uint16_t *pulsewidth;
    uint16_t setpower;
    uint16_t activepower;
    uint8_t magneticlevel;
    uint8_t fanlevel;
	quasi_driver();
	void (*init)();
	void (*before_start)();
	void (*after_stop)();
	void tick_ms();
    void (* start_adc)(ADC_t adc);
    void result_adc(uint16_t *adc);	
	
}
