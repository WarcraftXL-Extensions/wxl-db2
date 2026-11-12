// SPDX-License-Identifier: GPL-3.0-or-later
// Declared tables: binding field and relation names, decoding, and validating a set of definitions.

#include "Db2Table.hpp"

#include "decode/Fail.hpp"

#include <algorithm>
#include <unordered_set>

namespace wxl_db2
{
    namespace
    {
        const Definition* FindDefinition(std::span<const Definition> definitions, std::string_view name)
        {
            for (const Definition& definition : definitions)
                if (definition.name == name) return &definition;
            return nullptr;
        }

        bool HasField(const Definition& definition, std::string_view name)
        {
            if (name == "@id" || name == "@parent") return true;
            return std::ranges::any_of(definition.fields, [name](const Field& field) { return field.name == name; });
        }

        uint16_t Elements(const Field& field) { return std::max<uint16_t>(1, field.elements); }
    }

    bool Table::Bind(const Definition& definition, std::vector<wdc5::FieldShape>& shapes, std::string* error)
    {
        *this = Table{};
        if (error) error->clear();
        if (definition.name.empty() || definition.filename.empty())
            return Fail(error, "DB2: table name and filename are required");
        if (definition.fields.empty())
            return Fail(error, "DB2: " + std::string(definition.name) + " has no physical fields");

        shapes.reserve(definition.fields.size());
        m_fields.reserve(definition.fields.size());
        for (size_t i = 0; i < definition.fields.size(); ++i)
        {
            const Field& field = definition.fields[i];
            if (field.name.empty() || !m_fields.emplace(std::string(field.name), i).second)
                return Fail(error, "DB2: " + std::string(definition.name) + " has an empty or duplicate field name");
            shapes.push_back({Elements(field), field.string});
        }

        for (const Relation& relation : definition.relations)
        {
            RelationBinding binding{relation.source, kMissingField, relation.sourceElement};
            if (relation.source == RelationSource::Field)
            {
                const auto field = m_fields.find(relation.sourceField);
                if (field == m_fields.end())
                    return Fail(error, "DB2: relation " + std::string(relation.name) + " names an unknown source field");
                binding.field = field->second;
                if (binding.element >= Elements(definition.fields[binding.field]))
                    return Fail(error, "DB2: relation " + std::string(relation.name) + " has an invalid array element");
            }
            if (relation.name.empty() || !m_relations.emplace(std::string(relation.name), binding).second)
                return Fail(error, "DB2: " + std::string(definition.name) + " has an empty or duplicate relation name");
        }
        return true;
    }

    bool Table::LoadBytes(const Definition& definition, const void* bytes, size_t size, std::string* error)
    {
        std::vector<wdc5::FieldShape> shapes;
        return Bind(definition, shapes, error) && m_table.Load(bytes, size, shapes, definition.layoutHash, error);
    }

    uint32_t Table::Value(const wdc5::Row& row, size_t field, size_t element) const noexcept
    {
        return m_table.Value(row, field, element);
    }

    uint32_t Table::Value(const wdc5::Row& row, std::string_view field, size_t element) const noexcept
    {
        const size_t index = FieldIndex(field);
        return index == kMissingField ? 0 : m_table.Value(row, index, element);
    }

    size_t Table::FieldIndex(std::string_view field) const noexcept
    {
        const auto it = m_fields.find(field);
        return it == m_fields.end() ? kMissingField : it->second;
    }

    size_t Table::ElementCount(std::string_view field) const noexcept
    {
        const size_t index = FieldIndex(field);
        return index == kMissingField ? 0 : m_table.ElementCount(index);
    }

    const char* Table::String(const wdc5::Row& row, std::string_view field, size_t element) const noexcept
    {
        const size_t index = FieldIndex(field);
        return index == kMissingField ? nullptr : m_table.String(row, index, element);
    }

    uint32_t Table::RelationKey(const wdc5::Row& row, std::string_view relation) const noexcept
    {
        const auto it = m_relations.find(relation);
        if (it == m_relations.end()) return 0;
        switch (it->second.source)
        {
            case RelationSource::RowId: return row.id;
            case RelationSource::ParentId: return row.parentId;
            case RelationSource::Field: return m_table.Value(row, it->second.field, it->second.element);
        }
        return 0;
    }

    bool ValidateDefinitions(std::span<const Definition> definitions, std::string* error)
    {
        if (error) error->clear();
        std::unordered_set<std::string_view> names;
        for (const Definition& definition : definitions)
        {
            if (definition.name.empty() || definition.filename.empty() || definition.fields.empty())
                return Fail(error, "DB2: every definition needs a name, filename, and physical fields");
            if (!names.emplace(definition.name).second)
                return Fail(error, "DB2: duplicate table definition " + std::string(definition.name));
            std::unordered_set<std::string_view> fields;
            for (const Field& field : definition.fields)
                if (field.name.empty() || !fields.emplace(field.name).second)
                    return Fail(error, "DB2: duplicate or empty field in " + std::string(definition.name));
        }

        for (const Definition& definition : definitions)
        {
            for (const Relation& relation : definition.relations)
            {
                if (relation.name.empty() || relation.targetTable.empty())
                    return Fail(error, "DB2: incomplete relation in " + std::string(definition.name));
                if (relation.source == RelationSource::Field && !HasField(definition, relation.sourceField))
                    return Fail(error, "DB2: relation source field is absent from " + std::string(definition.name));
                const Definition* target = FindDefinition(definitions, relation.targetTable);
                if (!target)
                    return Fail(error, "DB2: relation target table " + std::string(relation.targetTable) + " is not declared");
                if (!HasField(*target, relation.targetField))
                    return Fail(error, "DB2: relation target field is absent from " + std::string(target->name));
            }
        }
        return true;
    }
}
