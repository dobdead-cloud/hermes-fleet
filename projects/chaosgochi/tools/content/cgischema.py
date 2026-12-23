"""Мини-валидатор JSON Schema 2020-12 для контента Chaosgochi (stdlib).

Поддерживает только то, что встречается в схемах контента:
type/enum/const/pattern/minLength/maxLength/minimum/maximum/items/minItems/
maxItems/uniqueItems/properties/required/additionalProperties/minProperties/
$ref/$defs/allOf/anyOf/oneOf/not/if-then. Внешних зависимостей нет —
на ноутбуке нет jsonschema (pip отсутствует).
"""
from __future__ import annotations

import re

TYPES = {
    "null": type(None),
    "object": dict,
    "array": list,
    "string": str,
    "integer": int,
    "number": (int, float),
    "boolean": bool,
}


def _is_type(value, name):
    if name == "null":
        return value is None
    if name == "object":
        return isinstance(value, dict)
    if name == "array":
        return isinstance(value, list)
    if name == "string":
        return isinstance(value, str)
    if name == "boolean":
        return isinstance(value, bool)
    if name == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if name == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    return False


def _resolve_ref(ref, root):
    if not ref.startswith("#/"):
        raise ValueError(f"поддерживаются только локальные $ref: {ref}")
    node = root
    for part in ref[2:].split("/"):
        node = node[part]
    return node


def _unique(items):
    seen = []
    for item in items:
        if item in seen:
            return False
        seen.append(item)
    return True


def _sub_validate(instance, schema, root, path):
    """Возвращает список ошибок (без записи в общий список)."""
    out = []
    validate(instance, schema, root, path, out)
    return out


def validate(instance, schema, root, path, errors):
    if not isinstance(schema, dict):
        return
    if "$ref" in schema:
        validate(instance, _resolve_ref(schema["$ref"], root), root, path, errors)
        # "$ref" в 2020-12 не отменяет соседние ключи, но в наших схемах их нет.

    if "type" in schema:
        names = schema["type"] if isinstance(schema["type"], list) else [schema["type"]]
        if not any(_is_type(instance, n) for n in names):
            errors.append(f"{path}: тип {type(instance).__name__}, ожидается {'|'.join(names)}")
            return

    if "enum" in schema and instance not in schema["enum"]:
        errors.append(f"{path}: значение {instance!r} не из enum")
    if "const" in schema and instance != schema["const"]:
        errors.append(f"{path}: значение {instance!r} != const {schema['const']!r}")

    if isinstance(instance, str):
        if "minLength" in schema and len(instance) < schema["minLength"]:
            errors.append(f"{path}: длина {len(instance)} < {schema['minLength']}")
        if "maxLength" in schema and len(instance) > schema["maxLength"]:
            errors.append(f"{path}: длина {len(instance)} > {schema['maxLength']}")
        if "pattern" in schema and re.search(schema["pattern"], instance) is None:
            errors.append(f"{path}: {instance!r} не соответствует {schema['pattern']}")

    if isinstance(instance, (int, float)) and not isinstance(instance, bool):
        if "minimum" in schema and instance < schema["minimum"]:
            errors.append(f"{path}: {instance} < minimum {schema['minimum']}")
        if "maximum" in schema and instance > schema["maximum"]:
            errors.append(f"{path}: {instance} > maximum {schema['maximum']}")

    if isinstance(instance, list):
        if "minItems" in schema and len(instance) < schema["minItems"]:
            errors.append(f"{path}: элементов {len(instance)} < {schema['minItems']}")
        if "maxItems" in schema and len(instance) > schema["maxItems"]:
            errors.append(f"{path}: элементов {len(instance)} > {schema['maxItems']}")
        if schema.get("uniqueItems") and not _unique(instance):
            errors.append(f"{path}: элементы не уникальны")
        if "items" in schema:
            for i, item in enumerate(instance):
                validate(item, schema["items"], root, f"{path}[{i}]", errors)

    if isinstance(instance, dict):
        props = schema.get("properties", {})
        for req in schema.get("required", []):
            if req not in instance:
                errors.append(f"{path}: нет обязательного поля {req!r}")
        if "minProperties" in schema and len(instance) < schema["minProperties"]:
            errors.append(f"{path}: полей {len(instance)} < {schema['minProperties']}")
        if schema.get("additionalProperties") is False:
            for key in instance:
                if key not in props:
                    errors.append(f"{path}: лишнее поле {key!r}")
        for key, sub in props.items():
            if key in instance:
                validate(instance[key], sub, root, f"{path}.{key}", errors)

    if "allOf" in schema:
        for sub in schema["allOf"]:
            validate(instance, sub, root, path, errors)

    if "anyOf" in schema:
        if not any(not _sub_validate(instance, sub, root, path) for sub in schema["anyOf"]):
            errors.append(f"{path}: не подходит ни под одну ветку anyOf")

    if "oneOf" in schema:
        hits = sum(1 for sub in schema["oneOf"] if not _sub_validate(instance, sub, root, path))
        if hits != 1:
            errors.append(f"{path}: веток oneOf совпало {hits}, нужна ровно одна")

    if "not" in schema:
        if not _sub_validate(instance, schema["not"], root, path):
            errors.append(f"{path}: нарушено ограничение not")

    if "if" in schema:
        cond_ok = not _sub_validate(instance, schema["if"], root, path)
        if cond_ok and "then" in schema:
            validate(instance, schema["then"], root, path, errors)
        if (not cond_ok) and "else" in schema:
            validate(instance, schema["else"], root, path, errors)
