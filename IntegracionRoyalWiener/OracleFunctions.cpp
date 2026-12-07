#include "pch.h"
#include "OracleFunctions.h"
#include "OracleODBC.h"

#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <cstdio>
#include <cstring>

// =====================================================
// VALIDAR FUNCIONES PERMITIDAS
// =====================================================

static bool EsFuncionPermitida(const char* funcion)
{
    const char* funciones[] =
    {
        "f_suppliers",
        "f_tax_registrations",
        "f_addresses",
        "f_sites",
        "f_assignments",
        "f_account_owners",
        "f_payments_external_payees",
        "f_external_bank_accounts"
    };

    const int cantidadFunciones =
        sizeof(funciones) / sizeof(funciones[0]);

    for (int i = 0; i < cantidadFunciones; i++)
    {
        if (strcmp(funcion, funciones[i]) == 0)
        {
            return true;
        }
    }

    return false;
}


// =====================================================
// RECUPERAR ERROR ODBC
// =====================================================

static void ObtenerErrorSentencia(
    SQLHSTMT hStmt,
    char* respuesta,
    int capacidad,
    const char* prefijo)
{
    SQLCHAR estado[6] = { 0 };
    SQLINTEGER codigoError = 0;
    SQLCHAR mensaje[512] = { 0 };
    SQLSMALLINT longitudMensaje = 0;

    SQLRETURN resultado = SQLGetDiagRecA(
        SQL_HANDLE_STMT,
        hStmt,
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
// EJECUTAR FUNCION ORACLE Y RECUPERAR JSON
// =====================================================

int __stdcall Oracle_EjecutarFuncionJSON(
    const char* dsn,
    const char* usuario,
    const char* clave,
    const char* funcion,
    long supplier,
    const char* company,
    char* respuesta,
    int capacidad)
{
    // 1. Validar parámetros.
    if (dsn == nullptr ||
        usuario == nullptr ||
        clave == nullptr ||
        funcion == nullptr ||
        company == nullptr ||
        respuesta == nullptr ||
        capacidad <= 0)
    {
        return 0;
    }

    respuesta[0] = '\0';

    // 2. Validar nombre de función.
    if (!EsFuncionPermitida(funcion))
    {
        strcpy_s(
            respuesta,
            capacidad,
            "Funcion Oracle no permitida"
        );

        return 0;
    }

    // 3. Abrir conexión reutilizando OracleODBC.
    OracleConexion* conexion = Oracle_AbrirConexion(
        dsn,
        usuario,
        clave,
        respuesta,
        capacidad
    );

    if (conexion == nullptr)
        return 0;

    SQLHSTMT hStmt = SQL_NULL_HSTMT;

    SQLRETURN resultado;

    SQLINTEGER numeroSupplier = (SQLINTEGER)supplier;
    SQLLEN indicadorSupplier = 0;
    SQLLEN indicadorCompany = SQL_NTS;

    char consulta[500] = { 0 };

    int estado = 0;
    bool resultadoRecuperado = false;

    // 4. Construir consulta.
    sprintf_s(
        consulta,
        sizeof(consulta),
        "SELECT WIENER.PKG_SPRING_SUPPLIER_JSON_V2.%s(?, ?) FROM DUAL",
        funcion
    );

    do
    {
        // 5. Crear sentencia.
        resultado = SQLAllocHandle(
            SQL_HANDLE_STMT,
            conexion->hDbc,
            &hStmt
        );

        if (!SQL_SUCCEEDED(resultado))
        {
            strcpy_s(
                respuesta,
                capacidad,
                "Error al crear sentencia SQL"
            );

            break;
        }

        // 6. Preparar consulta.
        resultado = SQLPrepareA(
            hStmt,
            (SQLCHAR*)consulta,
            SQL_NTS
        );

        if (!SQL_SUCCEEDED(resultado))
        {
            ObtenerErrorSentencia(
                hStmt,
                respuesta,
                capacidad,
                "Error al preparar consulta"
            );

            break;
        }

        // 7. Enlazar primer parámetro NUMBER.
        resultado = SQLBindParameter(
            hStmt,
            1,
            SQL_PARAM_INPUT,
            SQL_C_SLONG,
            SQL_INTEGER,
            10,
            0,
            &numeroSupplier,
            sizeof(numeroSupplier),
            &indicadorSupplier
        );

        if (!SQL_SUCCEEDED(resultado))
        {
            ObtenerErrorSentencia(
                hStmt,
                respuesta,
                capacidad,
                "Error al enlazar parametro NUMBER"
            );

            break;
        }

        // 8. Enlazar segundo parámetro VARCHAR2.
        resultado = SQLBindParameter(
            hStmt,
            2,
            SQL_PARAM_INPUT,
            SQL_C_CHAR,
            SQL_VARCHAR,
            (SQLULEN)strlen(company),
            0,
            (SQLPOINTER)company,
            (SQLLEN)(strlen(company) + 1),
            &indicadorCompany
        );

        if (!SQL_SUCCEEDED(resultado))
        {
            ObtenerErrorSentencia(
                hStmt,
                respuesta,
                capacidad,
                "Error al enlazar parametro VARCHAR2"
            );

            break;
        }

        // 9. Ejecutar consulta.
        resultado = SQLExecute(hStmt);

        if (!SQL_SUCCEEDED(resultado))
        {
            ObtenerErrorSentencia(
                hStmt,
                respuesta,
                capacidad,
                "Error al ejecutar funcion Oracle"
            );

            break;
        }

        // 10. Obtener fila.
        resultado = SQLFetch(hStmt);

        if (resultado == SQL_NO_DATA)
        {
            strcpy_s(
                respuesta,
                capacidad,
                "La consulta no devolvio filas"
            );

            break;
        }

        if (!SQL_SUCCEEDED(resultado))
        {
            ObtenerErrorSentencia(
                hStmt,
                respuesta,
                capacidad,
                "Error al recuperar fila"
            );

            break;
        }

        // 11. Recuperar CLOB por bloques.
        char bloque[2048] = { 0 };

        size_t usados = 0;

        while (true)
        {
            memset(bloque, 0, sizeof(bloque));

            SQLLEN indicador = 0;

            resultado = SQLGetData(
                hStmt,
                1,
                SQL_C_CHAR,
                bloque,
                sizeof(bloque),
                &indicador
            );

            if (resultado == SQL_NO_DATA)
                break;

            if (!SQL_SUCCEEDED(resultado))
            {
                ObtenerErrorSentencia(
                    hStmt,
                    respuesta,
                    capacidad,
                    "Error al recuperar CLOB"
                );

                usados = 0;
                break;
            }

            if (indicador == SQL_NULL_DATA)
            {
                strcpy_s(
                    respuesta,
                    capacidad,
                    "La funcion Oracle devolvio NULL"
                );

                usados = 0;
                break;
            }

            resultadoRecuperado = true;

            size_t longitudBloque = strlen(bloque);

            // Comprobar que el buffer tenga espacio.
            if (longitudBloque >= (size_t)capacidad ||
                usados + longitudBloque >= (size_t)capacidad)
            {
                strcpy_s(
                    respuesta,
                    capacidad,
                    "El JSON supera la capacidad del buffer"
                );

                usados = 0;
                resultadoRecuperado = false;
                break;
            }

            memcpy(
                respuesta + usados,
                bloque,
                longitudBloque
            );

            usados += longitudBloque;

            respuesta[usados] = '\0';

            // SQL_SUCCESS_WITH_INFO normalmente indica
            // que hay más datos por recuperar.
            if (resultado == SQL_SUCCESS)
                break;
        }

        if (resultadoRecuperado)
        {
            estado = 1;
        }

    } while (false);

    // 12. Liberar sentencia.
    if (hStmt != SQL_NULL_HSTMT)
    {
        SQLFreeHandle(
            SQL_HANDLE_STMT,
            hStmt
        );
    }

    // 13. Cerrar conexión.
    Oracle_CerrarConexion(conexion);

    return estado;
}