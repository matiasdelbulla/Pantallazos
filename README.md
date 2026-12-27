# Pantallazos

Programa para Windows 10 y 11 (64 bits) que saca capturas de toda la pantalla con una tecla.

![Ventana de Pantallazos](imagenes/ventana.png)

## Instalar

1. Descarga [Instalar-Pantallazos.exe](https://github.com/matiasdelbulla/Pantallazos/releases/latest/download/Instalar-Pantallazos.exe).
2. Ábrelo. No pide permisos de administrador.
3. Si Windows muestra un aviso azul, presiona **Más información** y luego **Ejecutar de todas formas**.

Para sacar un pantallazo, presiona **F8**. Puedes cambiar la tecla en la ventana del programa.

## Qué puedes configurar

- La tecla o combinación, la carpeta y el nombre de las fotos.
- Todas las pantallas, solo la principal o la pantalla donde está el mouse.
- PNG o JPG, con la calidad que quieras y el peso de cada foto a la vista.
- Tamaño, espera, sonido, notificación, puntero del mouse y copia al portapapeles.

## Actualizaciones

El programa revisa este repositorio al abrirse y cada 6 horas. Si hay una versión nueva, la descarga, comprueba su huella SHA-256 y la instala cuando la ventana está cerrada. Se puede apagar en **Opciones**.

### Publicar una versión nueva

1. Cambia el número en `src/version.h`, en las dos líneas.
2. Escribe los cambios en `NOVEDADES.md`.
3. Sube los cambios a `main`. GitHub compila el instalador y lo publica.

## Compilar

En Ubuntu 24.04:

```bash
sudo apt install nsis g++-mingw-w64-x86-64-posix cmake nasm
./compilar.sh
```

## Componentes de terceros

Usa la tipografía [Archivo](licencias/Archivo-OFL.txt) y [libjpeg-turbo](licencias/libjpeg-turbo.md). This software is based in part on the work of the Independent JPEG Group.
