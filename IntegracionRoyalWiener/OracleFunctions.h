#pragma once

#ifdef INTEGRACIONROYALWIENER_EXPORTS
#define ORACLE_FUNCTIONS_API extern "C" __declspec(dllexport)
#else
#define ORACLE_FUNCTIONS_API extern "C" __declspec(dllimport)
#endif

ORACLE_FUNCTIONS_API int __stdcall Oracle_EjecutarFuncionJSON(
    const char* dsn,
    const char* usuario,
    const char* clave,
    const char* funcion,
    long supplier,
    const char* company,
    char* respuesta,
    int capacidad
);