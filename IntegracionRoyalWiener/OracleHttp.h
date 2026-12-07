
#pragma once

#include "OracleFunctions.h"

ORACLE_FUNCTIONS_API int __stdcall Oracle_EnviarJSON(
    const char* url,
    const char* usuario,
    const char* clave,
    const char* json,
    char* respuesta,
    int capacidad
);
