#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <math.h>
#include <malloc.h>


#include "psim.h"

struct MyData
{
    double nsum;
    double sum ;
    double rms ;

    double Tperiod;
};

extern "C" {

    __declspec(dllexport) void __cdecl SimulationStep(
        double t, double delt, double *in, double *out,
        int *pnError, char *szErrorMsg,
        void **ptrUserData, int nThreadIndex, void *pAppPtr)
    {
        MyData *data = (MyData *)(*ptrUserData);


        if(t >= (data->nsum * data->Tperiod))
        {
            data->nsum = data->nsum + 1.0;
            data->rms = sqrt(data->sum * delt / data->Tperiod);
            data->sum = 0.0;
        }

        out[0] = data->rms;
        data->sum = data->sum + (in[0] * in[0]);


        *pnError = 0; //Success
    }




    __declspec(dllexport)  void __cdecl
    SimulationBegin(
        const char *szId, int nInputCount, int nOutputCount,
        int nParameterCount, const char **pszParameters,
        int *pnError, char *szErrorMsg,
        void **ptrUserData, int nThreadIndex, void *AppPtr)
    {

        // Allocate	memory and initialize all variables here.
        MyData *data = (MyData *)malloc(sizeof(MyData));

        data->nsum = 0;
        data->sum = 0;
        data->rms = 0;

        data->Tperiod = 1.0 / 60.0;

        int nStatus = -1; // If the function succeeds, the value of nStatus will be 0.
        char szparam1[10];
        strcpy(szparam1, "");
        char szparam2[10];
        strcpy(szparam2, "Freq");
        double fFrequency = GetPsimValue(nThreadIndex, AppPtr, szparam1, szparam2, nStatus);

        if(fFrequency == 0)
        {
            fFrequency = 60.0;
        }

        data->Tperiod = 1.0 / fFrequency;

        // ptrUserData will carry the data pointer to the right function and allows multiple instances of the same DLL to have their own data->
        *ptrUserData = data;

        *pnError = 0; //Success
    }


    __declspec(dllexport)  void __cdecl
    SimulationEnd(const char *szId, void **ptrUserData, int nThreadIndex, void *pAppPtr)
    {
        // data allocated in OPENSIMUSER is provided.
        MyData *data = (MyData *)(*ptrUserData);

        // Free all allocated memory here.
        if(data != NULL)
        {
            free(data);
        }





        *ptrUserData = NULL;
    }


}






// To compile and build the DLL file:
//
//  C:\TestCode>gcc -c rms_gcc.cpp
//  C:\TestCode>gcc -shared -o rms_gcc.dll rms_gcc.o







