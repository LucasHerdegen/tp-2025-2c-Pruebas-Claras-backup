#!/bin/bash

# ------------------------------------------------------------------------------
# ZONA DE CONFIGURACIÓN FIJA
# Estos valores se usarán como la parte "fija" de los archivos .config
# ------------------------------------------------------------------------------
IP_MASTER="127.0.0.1"
IP_STORAGE="127.0.0.1"
IP_QUERY_CONTROL="127.0.0.1"
IP_WORKER="127.0.0.1"
PUERTO_MASTER="9001"
PUERTO_STORAGE="9002"
PATH_SCRIPTS="./queries/"
LOG_LEVEL="INFO"

# ------------------------------------------------------------------------------
# Rutas a los archivos de configuración
# ------------------------------------------------------------------------------
MASTER_CONFIG="./master/master.config"
STORAGE_CONFIG="./storage/storage.config"
SUPERBLOCK_CONFIG="./storage/DIR_FileSystem/superblock.config"
QUERY_CONTROL_CONFIG="./query_control/query_control.config"
ALL_CONFIG_PATHS=("$MASTER_CONFIG" "$STORAGE_CONFIG" "$SUPERBLOCK_CONFIG" "$QUERY_CONTROL_CONFIG" "./worker/worker1.config" "./worker/worker2.config" "./worker/worker3.config" "./worker/worker4.config" "./worker/worker5.config" "./worker/worker6.config")

# Colores para los mensajes
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
NC='\033[0m' # No Color

# ==============================================================================
# FUNCIÓN DE LIMPIEZA INICIAL
# ==============================================================================

append_to_file() {
    local local_config_file=$1
    shift
    cat <<EOF > "$local_config_file"
$@
EOF
}

# ------------------------------------------------------------------------------
# BLOQUES DE CONFIGURACIÓN FIJA (Appenders)
# ------------------------------------------------------------------------------

append_master_fixed_config() {
    cat <<EOF >> "$MASTER_CONFIG"

PUERTO_ESCUCHA=$PUERTO_MASTER
LOG_LEVEL=$LOG_LEVEL
EOF
}

append_storage_fixed_config() {
    cat <<EOF >> "$STORAGE_CONFIG"

PUERTO_ESCUCHA=$PUERTO_STORAGE
PUNTO_MONTAJE=./DIR_FileSystem
LOG_LEVEL=$LOG_LEVEL
EOF
}

append_worker_fixed_config() {
    local worker_config_file=$1
    cat <<EOF >> "$worker_config_file"

IP_MASTER=$IP_MASTER
PUERTO_MASTER=$PUERTO_MASTER
IP_STORAGE=$IP_STORAGE
PUERTO_STORAGE=$PUERTO_STORAGE
PATH_SCRIPTS=$PATH_SCRIPTS
LOG_LEVEL=$LOG_LEVEL
EOF
}

append_query_control_fixed_config() {
    cat <<EOF > "$QUERY_CONTROL_CONFIG"
IP_MASTER=$IP_MASTER
PUERTO_MASTER=$PUERTO_MASTER
LOG_LEVEL=$LOG_LEVEL
EOF
}

# ------------------------------------------------------------------------------
# FUNCIONES AUXILIARES (Parseo de Argumentos)
# ------------------------------------------------------------------------------

parse_arguments() {
    for arg in "$@"; do
        case $arg in
            -m=*|--master=*)
                IP_MASTER="${arg#*=}"
                shift
                ;;
            -s=*|--storage=*)
                IP_STORAGE="${arg#*=}"
                shift
                ;;
            -q=*|--query=*)
                IP_QUERY_CONTROL="${arg#*=}"
                shift
                ;;
            -w=*|--worker=*)
                IP_WORKER="${arg#*=}"
                shift
                ;;
            *)
                if [[ ! "$arg" =~ ^- ]]; then
                    PRUEBA_NOMBRE="$arg"
                fi
                ;;
        esac
    done
}

# ==============================================================================
# FUNCIONES DE CONFIGURACIÓN POR PRUEBA
# ==============================================================================

# Prueba 1: Planificación (FIFO y Prioridades/Aging)
set_planificacion() {
    echo -e "${YELLOW}--- Configurando Prueba: Planificación (Master: $1) ---${NC}"
    local algoritmo="$1"
    local fresh_start_value="FALSE"
    local worker1_config="./worker/worker1.config"
    local worker2_config="./worker/worker2.config"

    if [ "$algoritmo" == "FIFO" ]; then
        fresh_start_value="TRUE"
    else
        fresh_start_value="FALSE"
    fi
    
    # ------------------- MASTER CONFIG -------------------
    cat <<EOF > "$MASTER_CONFIG"
ALGORITMO_PLANIFICACION=$algoritmo
TIEMPO_AGING=5000
EOF
    append_master_fixed_config
    
    # ------------------- STORAGE CONFIG -------------------
    cat <<EOF > "$STORAGE_CONFIG"
RETARDO_OPERACION=250
RETARDO_ACCESO_BLOQUE=250
FRESH_START=$fresh_start_value
EOF
    append_storage_fixed_config
    
    # ------------------- WORKER 1 CONFIG -------------------
    cat <<EOF > "$worker1_config"
TAM_MEMORIA=1024
RETARDO_MEMORIA=500
ALGORITMO_REEMPLAZO=LRU
EOF
    append_worker_fixed_config "$worker1_config"
    
    # ------------------- WORKER 2 CONFIG -------------------
    cat <<EOF > "$worker2_config"
TAM_MEMORIA=1024
RETARDO_MEMORIA=500
ALGORITMO_REEMPLAZO=CLOCK-M
EOF
    append_worker_fixed_config "$worker2_config"
    
    # ------------------- SUPERBLOCK CONFIG -------------------
    cat <<EOF > "$SUPERBLOCK_CONFIG"
FS_SIZE=65536
BLOCK_SIZE=16
EOF
    
    echo -e "Archivos creados/modificados: $MASTER_CONFIG, $STORAGE_CONFIG, $SUPERBLOCK_CONFIG, $worker1_config, $worker2_config."
}

# Prueba 2: Memoria Worker (CLOCK-M y LRU)
set_memoria() {
    echo -e "${YELLOW}--- Configurando Prueba: Memoria Worker ($1) ---${NC}"
    local worker_config="./worker/worker1.config"
    local reemplazo="$1"

    # ------------------- MASTER CONFIG -------------------
    cat <<EOF > "$MASTER_CONFIG"
ALGORITMO_PLANIFICACION=FIFO
TIEMPO_AGING=0
EOF
    append_master_fixed_config

    # ------------------- STORAGE CONFIG -------------------
    cat <<EOF > "$STORAGE_CONFIG"
RETARDO_OPERACION=500
RETARDO_ACCESO_BLOQUE=500
FRESH_START=FALSE
EOF
    append_storage_fixed_config

    # ------------------- WORKER CONFIG -------------------
    cat <<EOF > "$worker_config"
TAM_MEMORIA=48
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=$reemplazo
EOF
    append_worker_fixed_config "$worker_config"

    # ------------------- SUPERBLOCK CONFIG -------------------
    cat <<EOF > "$SUPERBLOCK_CONFIG"
FS_SIZE=65536
BLOCK_SIZE=16
EOF
    
    echo -e "Archivos creados/modificados: $MASTER_CONFIG, $STORAGE_CONFIG, $SUPERBLOCK_CONFIG, $worker_config."
}

# Prueba 3: Errores
set_errores() {
    echo -e "${YELLOW}--- Configurando Prueba: Errores ---${NC}"
    local worker_config="./worker/worker1.config"
    
    # ------------------- MASTER CONFIG -------------------
    cat <<EOF > "$MASTER_CONFIG"
ALGORITMO_PLANIFICACION=FIFO
TIEMPO_AGING=0
EOF
    append_master_fixed_config

    # ------------------- STORAGE CONFIG -------------------
    cat <<EOF > "$STORAGE_CONFIG"
RETARDO_OPERACION=500
RETARDO_ACCESO_BLOQUE=500
FRESH_START=FALSE
EOF
    append_storage_fixed_config

    # ------------------- WORKER CONFIG -------------------
    cat <<EOF > "$worker_config"
TAM_MEMORIA=256
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=LRU
EOF
    append_worker_fixed_config "$worker_config"

    # ------------------- SUPERBLOCK CONFIG -------------------
    cat <<EOF > "$SUPERBLOCK_CONFIG"
FS_SIZE=65536
BLOCK_SIZE=16
EOF
    
    echo -e "Archivos creados/modificados: $MASTER_CONFIG, $STORAGE_CONFIG, $SUPERBLOCK_CONFIG, $worker_config."
}

# Prueba 4: Storage (Deduplicación)
set_storage() {
    echo -e "${YELLOW}--- Configurando Prueba: Storage (Deduplicación) ---${NC}"
    local worker_config="./worker/worker1.config"
    
    # ------------------- MASTER CONFIG -------------------
    cat <<EOF > "$MASTER_CONFIG"
ALGORITMO_PLANIFICACION=PRIORIDADES
TIEMPO_AGING=0
EOF
    append_master_fixed_config

    # ------------------- STORAGE CONFIG -------------------
    cat <<EOF > "$STORAGE_CONFIG"
RETARDO_OPERACION=500
RETARDO_ACCESO_BLOQUE=500
FRESH_START=FALSE
EOF
    append_storage_fixed_config

    # ------------------- WORKER CONFIG -------------------
    cat <<EOF > "$worker_config"
TAM_MEMORIA=128
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=LRU
EOF
    append_worker_fixed_config "$worker_config"

    # ------------------- SUPERBLOCK CONFIG -------------------
    cat <<EOF > "$SUPERBLOCK_CONFIG"
FS_SIZE=65536
BLOCK_SIZE=16
EOF
    
    echo -e "Archivos creados/modificados: $MASTER_CONFIG, $STORAGE_CONFIG, $SUPERBLOCK_CONFIG, $worker_config."
}

# Prueba 5: Estabilidad General
set_estabilidad() {
    echo -e "${YELLOW}--- Configurando Prueba: Estabilidad General ---${NC}"
    
    # ------------------- MASTER CONFIG -------------------
    cat <<EOF > "$MASTER_CONFIG"
ALGORITMO_PLANIFICACION=PRIORIDADES
TIEMPO_AGING=250
EOF
    append_master_fixed_config

    # ------------------- STORAGE CONFIG -------------------
    cat <<EOF > "$STORAGE_CONFIG"
RETARDO_OPERACION=100
RETARDO_ACCESO_BLOQUE=100
FRESH_START=FALSE
EOF
    append_storage_fixed_config

    # ------------------- SUPERBLOCK CONFIG -------------------
    cat <<EOF > "$SUPERBLOCK_CONFIG"
FS_SIZE=65536
BLOCK_SIZE=16
EOF
    
    # ------------------- WORKER CONFIGS -------------------
    local worker_configs=("./worker/worker1.config" "./worker/worker2.config" "./worker/worker3.config" "./worker/worker4.config" "./worker/worker5.config" "./worker/worker6.config")
    local tam_memoria=(128 256 64 96 160 192)
    local retardo_memoria=(100 50 150 125 75 175)
    local reemplazo_algoritmo=("LRU" "CLOCK-M" "CLOCK-M" "LRU" "LRU" "CLOCK-M")
    
    for i in "${!worker_configs[@]}"; do
        local worker_config="${worker_configs[$i]}"
        local tam="${tam_memoria[$i]}"
        local retardo="${retardo_memoria[$i]}"
        local reemplazo="${reemplazo_algoritmo[$i]}"
        
        cat <<EOF > "$worker_config"
TAM_MEMORIA=$tam
RETARDO_MEMORIA=$retardo
ALGORITMO_REEMPLAZO=$reemplazo
EOF
        append_worker_fixed_config "$worker_config"
    done
    
    echo -e "Archivos creados/modificados: $MASTER_CONFIG, $STORAGE_CONFIG, $SUPERBLOCK_CONFIG, y los 6 workers."
}


# ==============================================================================
# LÓGICA PRINCIPAL DEL SCRIPT
# ==============================================================================

usage() {
    echo "Uso: $0 [nombre_prueba] [opciones]"
    echo ""
    echo "Nombres de prueba disponibles:"
    echo "  planificacion_fifo        - Prueba de Planificación (Master: FIFO)"
    echo "  planificacion_prioridades - Prueba de Planificación (Master: PRIORIDADES)"
    echo "  memoria_clockm            - Prueba Memoria Worker (CLOCK-M)"
    echo "  memoria_lru               - Prueba Memoria Worker (LRU)"
    echo "  errores                   - Prueba Errores"
    echo "  storage                   - Prueba Storage (Deduplicación)"
    echo "  estabilidad               - Prueba de Estabilidad General"
    echo ""
    echo "Opciones:"
    echo "  -m=IP, --master=IP    IP del módulo Master (default: 127.0.0.1)"
    echo "  -s=IP, --storage=IP   IP del módulo Storage (default: 127.0.0.1)"
    echo "  -q=IP, --query=IP     IP del módulo Query Control (default: 127.0.0.1)"
    echo "  -w=IP, --worker=IP    IP del módulo Worker (default: 127.0.0.1)"
    echo ""
    echo "Ejemplo:"
    echo "  $0 estabilidad -m=192.168.1.10 -s=192.168.1.11 -q=192.168.1.12 -w=192.168.1.13"
    exit 1
}

# ------------------------------------------------------------------------------
# Lógica de Ejecución
# ------------------------------------------------------------------------------

PRUEBA_NOMBRE=""
parse_arguments "$@"

if [ -z "$PRUEBA_NOMBRE" ]; then
    usage
fi

append_query_control_fixed_config # El config del Query Control es siempre el mismo

case "$PRUEBA_NOMBRE" in
    planificacion_fifo) set_planificacion FIFO ;;
    planificacion_prioridades) set_planificacion PRIORIDADES ;;
    memoria_clockm) set_memoria CLOCK-M ;;
    memoria_lru) set_memoria LRU ;;
    errores) set_errores ;;
    storage) set_storage ;;
    estabilidad) set_estabilidad ;;
    *)
        echo "Error: Nombre de prueba '$PRUEBA_NOMBRE' no reconocido."
        echo ""
        usage
        ;;
esac


echo -e "\n${GREEN}¡Configuración para la prueba '$PRUEBA_NOMBRE' aplicada con éxito! ✅${NC}"
echo -e "${YELLOW}IPs configuradas:${NC}"
echo "  - Master: $IP_MASTER:$PUERTO_MASTER"
echo "  - Storage: $IP_STORAGE:$PUERTO_STORAGE"
echo "  - Query Control: $IP_QUERY_CONTROL"
echo "  - Worker: $IP_WORKER"