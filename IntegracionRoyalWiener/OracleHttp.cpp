
#include "pch.h"
#include "OracleHttp.h"

#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <cstring>

#pragma comment(lib, "winhttp.lib")

// =====================================================
// CONVERTIR UTF-8 A UNICODE
// =====================================================

static std::wstring ConvertirAUnicode(const char* texto)
{
    if (texto == nullptr || texto[0] == '\0')
        return L"";

    int longitud = MultiByteToWideChar(
        CP_UTF8, 0, texto, -1, nullptr, 0
    );

    if (longitud <= 0)
        return L"";

    std::wstring resultado(longitud, L'\0');

    MultiByteToWideChar(
        CP_UTF8, 0, texto, -1,
        &resultado[0], longitud
    );

    resultado.resize(longitud - 1);

    return resultado;
}

// =====================================================
// CODIFICAR TEXTO EN BASE64
// =====================================================

static std::string CodificarBase64(const std::string& texto)
{
    static const char tabla[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789+/";

    std::string salida;

    for (size_t i = 0; i < texto.size(); i += 3)
    {
        unsigned int a = (unsigned char)texto[i];

        unsigned int b = i + 1 < texto.size()
            ? (unsigned char)texto[i + 1] : 0;

        unsigned int c = i + 2 < texto.size()
            ? (unsigned char)texto[i + 2] : 0;

        unsigned int valor = (a << 16) | (b << 8) | c;

        salida += tabla[(valor >> 18) & 0x3F];
        salida += tabla[(valor >> 12) & 0x3F];

        salida += (i + 1 < texto.size())
            ? tabla[(valor >> 6) & 0x3F] : '=';

        salida += (i + 2 < texto.size())
            ? tabla[valor & 0x3F] : '=';
    }

    return salida;
}

// =====================================================
// ENVIAR JSON MEDIANTE HTTP POST
//
// RETORNA:
//   200, 201, 400, 401, 500, etc. = codigo HTTP
//   0 = error de comunicacion o ejecucion local
//
// PARAMETRO respuesta:
//   Contiene el cuerpo de respuesta de Oracle Fusion.
// =====================================================

int __stdcall Oracle_EnviarJSON(
    const char* url,
    const char* usuario,
    const char* clave,
    const char* json,
    char* respuesta,
    int capacidad)
{
    if (!url || !usuario || !clave ||
        !json || !respuesta || capacidad <= 0)
        return 0;

    respuesta[0] = '\0';

    // Validar que se utilice HTTPS.
    if (strncmp(url, "https://", 8) != 0)
    {
        strcpy_s(respuesta, capacidad,
            "La URL debe utilizar HTTPS");

        return 0;
    }

    std::wstring urlW = ConvertirAUnicode(url);

    if (urlW.empty())
    {
        strcpy_s(respuesta, capacidad,
            "URL invalida");

        return 0;
    }

    HINTERNET hSession = nullptr;
    HINTERNET hConnect = nullptr;
    HINTERNET hRequest = nullptr;

    int codigoHTTP = 0;

    std::string cuerpoRespuesta;

    do
    {
        // =============================================
        // 1. ANALIZAR URL
        // =============================================

        URL_COMPONENTS componentes = {};

        componentes.dwStructSize = sizeof(componentes);
        componentes.dwSchemeLength = (DWORD)-1;
        componentes.dwHostNameLength = (DWORD)-1;
        componentes.dwUrlPathLength = (DWORD)-1;
        componentes.dwExtraInfoLength = (DWORD)-1;

        if (!WinHttpCrackUrl(
            urlW.c_str(), 0, 0, &componentes))
        {
            strcpy_s(respuesta, capacidad,
                "Error al analizar URL");

            break;
        }

        std::wstring host(
            componentes.lpszHostName,
            componentes.dwHostNameLength);

        std::wstring ruta(
            componentes.lpszUrlPath,
            componentes.dwUrlPathLength);

        if (componentes.dwExtraInfoLength > 0)
        {
            ruta.append(
                componentes.lpszExtraInfo,
                componentes.dwExtraInfoLength);
        }

        // =============================================
        // 2. ABRIR SESION WINHTTP
        // =============================================

        hSession = WinHttpOpen(
            L"RoyalWiener/1.0",
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0
        );

        if (!hSession)
        {
            strcpy_s(respuesta, capacidad,
                "Error al iniciar WinHTTP");

            break;
        }

        // =============================================
        // 3. CONECTAR AL SERVIDOR
        // =============================================

        hConnect = WinHttpConnect(
            hSession,
            host.c_str(),
            componentes.nPort,
            0
        );

        if (!hConnect)
        {
            strcpy_s(respuesta, capacidad,
                "Error al conectar con Oracle Fusion");

            break;
        }

        // =============================================
        // 4. CREAR SOLICITUD POST
        // =============================================

        hRequest = WinHttpOpenRequest(
            hConnect,
            L"POST",
            ruta.c_str(),
            nullptr,
            WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE
        );

        // =============================================
        // HABILITAR DESCOMPRESION GZIP Y DEFLATE
        // =============================================

        DWORD opcionesDescompresion =
            WINHTTP_DECOMPRESSION_FLAG_GZIP |
            WINHTTP_DECOMPRESSION_FLAG_DEFLATE;

        if (!WinHttpSetOption(
            hRequest,
            WINHTTP_OPTION_DECOMPRESSION,
            &opcionesDescompresion,
            sizeof(opcionesDescompresion)))
        {
            strcpy_s(respuesta, capacidad,
                "Error al habilitar descompresion GZIP");

            break;
        }


        if (!hRequest)
        {
            strcpy_s(respuesta, capacidad,
                "Error al crear solicitud HTTP");

            break;
        }

        // =============================================
        // 5. AUTENTICACION BASIC
        // =============================================

        std::string credenciales =
            std::string(usuario) + ":" + clave;

        std::string token =
            CodificarBase64(credenciales);

        std::wstring encabezados =
            L"Content-Type: application/json\r\n"
            L"Accept: application/json\r\n"
            L"Authorization: Basic ";

        encabezados +=
            std::wstring(token.begin(), token.end());

        encabezados += L"\r\n";

        // =============================================
        // 6. PREPARAR JSON
        // =============================================

        size_t longitudJSON = strlen(json);

        if (longitudJSON > MAXDWORD)
        {
            strcpy_s(respuesta, capacidad,
                "JSON demasiado grande");

            break;
        }

        // =============================================
        // 7. ENVIAR POST
        // =============================================

        BOOL enviado = WinHttpSendRequest(
            hRequest,
            encabezados.c_str(),
            (DWORD)-1L,
            (LPVOID)json,
            (DWORD)longitudJSON,
            (DWORD)longitudJSON,
            0
        );

        if (!enviado)
        {
            strcpy_s(respuesta, capacidad,
                "Error al enviar JSON a Oracle Fusion");

            break;
        }

        // =============================================
        // 8. RECIBIR RESPUESTA HTTP
        // =============================================

        if (!WinHttpReceiveResponse(
            hRequest, nullptr))
        {
            strcpy_s(respuesta, capacidad,
                "Error al recibir respuesta HTTP");

            break;
        }

        // =============================================
        // 9. OBTENER CODIGO HTTP
        // =============================================

        DWORD longitudEstado = sizeof(codigoHTTP);

        if (!WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE |
            WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &codigoHTTP,
            &longitudEstado,
            WINHTTP_NO_HEADER_INDEX))
        {
            strcpy_s(respuesta, capacidad,
                "No se pudo obtener codigo HTTP");

            codigoHTTP = 0;

            break;
        }

        // =============================================
        // 10. LEER RESPONSE DE ORACLE FUSION
        // =============================================

        while (true)
        {
            DWORD disponibles = 0;

            if (!WinHttpQueryDataAvailable(
                hRequest, &disponibles))
            {
                codigoHTTP = 0;

                strcpy_s(respuesta, capacidad,
                    "Error al consultar respuesta HTTP");

                break;
            }

            if (disponibles == 0)
                break;

            std::vector<char> bloque(disponibles);

            DWORD leidos = 0;

            if (!WinHttpReadData(
                hRequest,
                bloque.data(),
                disponibles,
                &leidos))
            {
                codigoHTTP = 0;

                strcpy_s(respuesta, capacidad,
                    "Error al leer respuesta HTTP");

                break;
            }

            if (leidos == 0)
                break;

            // Validar capacidad antes de acumular.
            if (cuerpoRespuesta.size() + leidos >=
                (size_t)capacidad)
            {
                codigoHTTP = 0;

                strcpy_s(respuesta, capacidad,
                    "La respuesta supera el buffer disponible");

                break;
            }

            cuerpoRespuesta.append(
                bloque.data(), leidos);
        }

        if (codigoHTTP == 0)
            break;

        // =============================================
        // 11. COPIAR RESPONSE AL BUFFER
        // =============================================

        memcpy(
            respuesta,
            cuerpoRespuesta.data(),
            cuerpoRespuesta.size()
        );

        respuesta[cuerpoRespuesta.size()] = '\0';

    } while (false);

    // =============================================
    // 12. LIBERAR RECURSOS
    // =============================================

    if (hRequest)
        WinHttpCloseHandle(hRequest);

    if (hConnect)
        WinHttpCloseHandle(hConnect);

    if (hSession)
        WinHttpCloseHandle(hSession);

    return codigoHTTP;
}
