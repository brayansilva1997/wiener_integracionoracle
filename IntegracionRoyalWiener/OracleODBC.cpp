#include "pch.h"
#include "OracleODBC.h"

#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <cstdio>
#include <cstring>
#include <new>

// =====================================================
// RECUPERAR ERROR ODBC
// =====================================================

static void ObtenerErrorODBC(
    SQLSMALLINT tipo,
    SQLHANDLE manejador,
    char* respuesta,
    int capacidad,
    const char* prefijo)
{
    SQLCHAR estado[6] = { 0 };
    SQLINTEGER codigoError = 0;
    SQLCHAR mensaje[512] = { 0 };
    SQLSMALLINT longitudMensaje = 0;

    SQLRETURN resultado = SQLGetDiagRecA(
        tipo,
        manejador,
        1,
        estado,
        &codigoError,
        mensaje,
        sizeof(mensaje),
        &longitudMensaje
    );

    if (SQL_SUCCEEDED(resultado))
    {
        sprintf_s(
            respuesta,
            capacidad,
            "%s [%s] Codigo [%ld]: %s",
            prefijo,
            estado,
            (long)codigoError,
            mensaje
        );
    }
    else
    {
        strcpy_s(respuesta, capacidad, prefijo);
    }
}


// =====================================================
// ABRIR CONEXION
// =====================================================

OracleConexion* __stdcall Oracle_AbrirConexion(
    const char* dsn,
    const char* usuario,
    const char* clave,
    char* respuesta,
    int capacidad)
{
    if (dsn == nullptr ||
        usuario == nullptr ||
        clave == nullptr ||
        respuesta == nullptr ||
        capacidad <= 0)
    {
        return nullptr;
    }

    respuesta[0] = '\0';

    OracleConexion* conexion = new (std::nothrow) OracleConexion;

    if (conexion == nullptr)
    {
        strcpy_s(respuesta, capacidad,
            "No se pudo reservar memoria para la conexion");

        return nullptr;
    }

    conexion->hEnv = SQL_NULL_HENV;
    conexion->hDbc = SQL_NULL_HDBC;
    conexion->conectado = false;

    SQLRETURN resultado;

    // 1. Crear entorno ODBC.
    resultado = SQLAllocHandle(
        SQL_HANDLE_ENV,
        SQL_NULL_HANDLE,
        &conexion->hEnv
    );

    if (!SQL_SUCCEEDED(resultado))
    {
        strcpy_s(respuesta, capacidad,
            "Error al crear entorno ODBC");

        Oracle_CerrarConexion(conexion);
        return nullptr;
    }

    // 2. Configurar ODBC 3.
    resultado = SQLSetEnvAttr(
        conexion->hEnv,
        SQL_ATTR_ODBC_VERSION,
        (SQLPOINTER)SQL_OV_ODBC3,
        0
    );

    if (!SQL_SUCCEEDED(resultado))
    {
        strcpy_s(respuesta, capacidad,
            "Error al configurar ODBC");

        Oracle_CerrarConexion(conexion);
        return nullptr;
    }

    // 3. Crear conexión.
    resultado = SQLAllocHandle(
        SQL_HANDLE_DBC,
        conexion->hEnv,
        &conexion->hDbc
    );

    if (!SQL_SUCCEEDED(resultado))
    {
        strcpy_s(respuesta, capacidad,
            "Error al crear conexion ODBC");

        Oracle_CerrarConexion(conexion);
        return nullptr;
    }

    // 4. Construir cadena de conexión.
    char cadenaConexion[1024] = { 0 };

    int longitud = sprintf_s(
        cadenaConexion,
        sizeof(cadenaConexion),
        "DSN=%s;UID=%s;PWD=%s;",
        dsn,
        usuario,
        clave
    );

    if (longitud < 0)
    {
        strcpy_s(respuesta, capacidad,
            "Error al construir cadena de conexion");

        Oracle_CerrarConexion(conexion);
        return nullptr;
    }

    // 5. Conectar con Oracle.
    resultado = SQLDriverConnectA(
        conexion->hDbc,
        NULL,
        (SQLCHAR*)cadenaConexion,
        SQL_NTS,
        NULL,
        0,
        NULL,
        SQL_DRIVER_NOPROMPT
    );

    if (!SQL_SUCCEEDED(resultado))
    {
        ObtenerErrorODBC(
            SQL_HANDLE_DBC,
            conexion->hDbc,
            respuesta,
            capacidad,
            "Error al conectar con Oracle"
        );

        Oracle_CerrarConexion(conexion);
        return nullptr;
    }

    conexion->conectado = true;

    strcpy_s(
        respuesta,
        capacidad,
        "CONEXION EXITOSA CON ORACLE"
    );

    return conexion;
}


// =====================================================
// CERRAR CONEXION
// =====================================================

void __stdcall Oracle_CerrarConexion(
    OracleConexion* conexion)
{
    if (conexion == nullptr)
        return;

    if (conexion->hDbc != SQL_NULL_HDBC)
    {
        if (conexion->conectado)
        {
            SQLDisconnect(conexion->hDbc);
            conexion->conectado = false;
        }

        SQLFreeHandle(
            SQL_HANDLE_DBC,
            conexion->hDbc
        );

        conexion->hDbc = SQL_NULL_HDBC;
    }

    if (conexion->hEnv != SQL_NULL_HENV)
    {
        SQLFreeHandle(
            SQL_HANDLE_ENV,
            conexion->hEnv
        );

        conexion->hEnv = SQL_NULL_HENV;
    }

    delete conexion;
}


// =====================================================
// PROBAR CONEXION
// =====================================================

int __stdcall Oracle_TestConexion(
    const char* dsn,
    const char* usuario,
    const char* clave,
    char* respuesta,
    int capacidad)
{
    OracleConexion* conexion = Oracle_AbrirConexion(
        dsn,
        usuario,
        clave,
        respuesta,
        capacidad
    );

    if (conexion == nullptr)
        return 0;

    Oracle_CerrarConexion(conexion);

    strcpy_s(
        respuesta,
        capacidad,
        "CONEXION EXITOSA CON ORACLE"
    );

    return 1;
}