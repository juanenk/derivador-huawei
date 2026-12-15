# KoerSolar remoto

Web en PHP para ver KoerSolar desde fuera de casa. KoerSolar envía su estado cada 10 s
a esta web, y la web guarda el historial y le pasa las órdenes de activar o desactivar
el control. No hace falta abrir puertos en el router: la conexión sale de casa.

Necesita PHP 8.1 o posterior con SQLite (pdo_sqlite) y HTTPS. No hace falta base de datos MySQL.

## Publicación desde GitHub (Hostinger)

Cada cambio en `web-remota/` que llega a `main` se publica solo en la rama `web` del
repositorio (`.github/workflows/publicar-web.yml`). Hostinger → *Git* descarga esa rama en
la carpeta del subdominio y se actualiza sola con el webhook de despliegue automático.

Instalación actual: **https://solar.hotelperros.com** (Hostinger, sitio PHP, rama `web` → `public_html`,
«Implementación automática» activada). DNS en Cloudflare: registro A `solar` → IP del servidor de
Hostinger, en modo «Solo DNS».

## Instalación a mano

1. **Crea el subdominio** en el panel del hosting, por ejemplo `solar.hotelperros.com`,
   y activa su certificado HTTPS (Let's Encrypt), igual que con `agenda`.
2. **Sube el contenido de esta carpeta** a la carpeta del subdominio, con el administrador
   de archivos del hosting o por FTP: `index.php`, `api.php`, `lib.php`, `app.js`,
   `app.css`, `icon.svg`, `.htaccess` y la carpeta `data` (con su `.htaccess`).
   Los archivos que empiezan por punto a veces están ocultos: activa «mostrar ocultos».
3. **Abre la web enseguida** (https://solar.hotelperros.com) y elige la contraseña del panel.
   La instalación solo se puede hacer una vez: hazla nada más subir los archivos.
4. La web te mostrará la **dirección de recepción** y la **clave del equipo**. Cópialas.
5. En la web de KoerSolar en casa, ve a **Configuración → Acceso remoto**, marca
   «Enviar el estado a la web remota», pega la dirección y la clave, y pulsa *Guardar*.
6. En unos 10 s el panel mostrará «En línea».

## Qué hay en el panel

- **Ahora**:
  - red, producción y potencia a las resistencias;
  - fases y salidas;
  - copia de la pantalla de la placa;
  - energía de hoy y sucesos (desconexiones, órdenes).
  
  El botón activa o desactiva el control automático. Por seguridad, las pruebas de los SSR
  y la configuración solo se pueden hacer desde casa.
- **Día**: curvas cada minuto de la producción, las resistencias y la red.
- **Mes y Año**: energía producida, aprovechada, comprada y salida a la red.
  También muestra lo que habrías comprado si el contador de la compañía no sumara las fases.
- **Ajustes**: generar otra clave del equipo y cambiar la contraseña.

## Seguridad

- Los datos van por HTTPS. KoerSolar comprueba el certificado (Let's Encrypt).
- Los datos se guardan **fuera de la carpeta pública**, en `../koersolar-data/`. Si el
  hosting no deja crearla, van a `data/`, que no se puede descargar (`.htaccess`). El nombre
  de la base de datos es además aleatorio. Una publicación nueva desde Git no los toca.
- La contraseña y la clave del equipo se guardan cifradas (hash) en `ajustes.php`.
- 10 contraseñas erróneas bloquean el acceso 15 minutos.
- **Si olvidas la contraseña**: borra `koersolar-data/ajustes.php` (o `data/ajustes.php`) por FTP y vuelve a instalar. El historial
  se conserva en el archivo `.sqlite`, pero la nueva instalación crea una base de datos nueva.
  Si quieres conservar el historial, avisa antes de reinstalar.

## Probar en el PC

```
php -S 127.0.0.1:8088 -t web-remota
python test/test_web_remota.py http://127.0.0.1:8088
```
(`test/run_tests.ps1` lo hace solo, sobre una copia limpia.)
