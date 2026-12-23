# Simulación de un culto

Prueba todo el ecosistema de principio a fin, sin tocar cuentas reales:

- **Computadora B (transmisión):** un Windows de GitHub Actions con el instalador de JC Hub y el JC Stream compilado.
- **Computadora A (letras):** un Linux dentro de WSL, con su propia dirección de red, JC Hub y JC Lyrics.
- **Cámara:** una cámara virtual de Windows que entrega 2560x1440 (2K), en lugar del iPhone con Camo.
- **Plataformas:** un servidor RTMP propio (MediaMTX) que graba lo que recibirían Facebook, Instagram y TikTok.

`culto.py` maneja las ventanas como lo haría una persona, corta la red a la mitad y deja las capturas y las
grabaciones; `informe.py` las revisa. En `versiones.env` se eligen las compilaciones que se prueban.
