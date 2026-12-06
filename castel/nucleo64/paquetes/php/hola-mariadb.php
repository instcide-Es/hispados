<?php
// Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
// hola-mariadb.php - Hispa-Servidor, fase 1: PHP habla con MariaDB (por
// 127.0.0.1:3306) con mysqli y con PDO: «SELECT 1+1». Para la prueba de la
// pila (pruebas_servidor.sh) cuando esté el servicio «mariadb». La cuenta y la
// contraseña, de la petición (?u=...&c=...) o «prueba»/«prueba».
header('Content-Type: text/plain; charset=utf-8');
$u = $_GET['u'] ?? 'prueba';
$c = $_GET['c'] ?? 'prueba';
mysqli_report(MYSQLI_REPORT_ERROR | MYSQLI_REPORT_STRICT);
try {
    $m = new mysqli('127.0.0.1', $u, $c, '', 3306);
    $r = $m->query('SELECT 1+1 AS s')->fetch_assoc();
    echo 'mysqli: 1+1=', $r['s'], ' (', $m->server_info, ")\n";
    $m->close();
} catch (Throwable $e) {
    echo 'mysqli: MAL: ', $e->getMessage(), "\n";
}
try {
    $p = new PDO('mysql:host=127.0.0.1;port=3306', $u, $c, [PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION]);
    echo 'PDO: 1+1=', $p->query('SELECT 1+1')->fetchColumn(), "\n";
} catch (Throwable $e) {
    echo 'PDO: MAL: ', $e->getMessage(), "\n";
}
