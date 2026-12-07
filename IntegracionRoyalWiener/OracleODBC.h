#pragma once

#include <sql.h>

#ifdef INTEGRACIONROYALWIENER_EXPORTS
#define ORACLE_API extern "C" __declspec(dllexport)
#else
#define ORACLE_API extern "C" __declspec(dllimport)
#endif

// Mantiene los manejadores de la conexión.
struct OracleConexion
{
    SQLHENV hEnv;
    SQLHDBC hDbc;
    bool conectado;
};

// Abre una conexión con Oracle.
ORACLE_API OracleConexion* __stdcall Oracle_AbrirConexion(
    const char* dsn,
    const char* usuario,
    const char* clave,
    char* respuesta,
    int capacidad
);

// Cierra la conexión y libera los recursos.
ORACLE_API void __stdcall Oracle_CerrarConexion(
    OracleConexion* conexion
);

// Prueba la conexión.
ORACLE_API int __stdcall Oracle_TestConexion(
    const char* dsn,
    const char* usuario,
    const char* clave,
    char* respuesta,
    int capacidad
);