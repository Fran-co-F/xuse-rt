# Reglas para trabajar en xuse-rt

1. **No adivinar.** Todo comportamiento sale del exe original (desensamblado o descompilado, que no va al repo) o de una medición.
2. **Citar** la función o dirección del original en cada handler. Lo que no se sabe se marca `PENDIENTE` y dice qué falta mirar.
3. **Sin spoilers**: quien lo dirige no jugó el juego. Ni texto del guion, ni nombres de escenas o archivos internos, ni descripciones
   de imágenes; tampoco en logs, commits o informes. Solo números.
4. **Sin archivos del juego** en el repo, ni tablas copiadas de él: se leen de la instalación.
5. C11, sin avisos con `-Wall -Wextra`. Sin POSIX ni Win32 en `src/`. Comentarios, mensajes y commits en español.
6. `Estado` no lleva punteros: se copia entero al abrir una subescena y al guardar.
7. Antes de dar algo por terminado: `make test`, `make asan` y `make comparar`, y los números en el informe. `make comparar` ejecuta el
   intérprete contra trazas grabadas del original: una diferencia es un error nuestro hasta demostrar lo contrario.
8. No abrir el juego original ni el control de quien trabaja en la máquina. Commits locales; el push lo decide quien dirige el proyecto.
